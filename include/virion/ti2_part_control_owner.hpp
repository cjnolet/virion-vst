#pragma once
#include "ti2_source_owner.hpp"
#include "ti2_control_receivers.hpp"
#include "ti2_filter_coefficient_owner.hpp"
#include <dsp_lab/runtime_fixed_interpolation.hpp>
#include <array>
#include <optional>

namespace virion::ti2::part_control {
using Word=std::int32_t;
namespace rt=dsp_lab::runtime;
inline bool word(Word value)noexcept{return value>=-8388608&&value<=8388607;}
inline Word transfer(std::int64_t accumulator)noexcept {
    return rt::floorShiftClampI64x2<24,24>({accumulator,0})[0];
}
// P52F53..6D: ordinary expanded records are EXTERNAL shared X/Y storage.
// X12 and Y12 name the same original cell. No inferred X-to-Y copy occurs.
struct Expanded {
    static constexpr unsigned wordCount=0x3b;
    std::array<Word,wordCount> cells{};
    Word& at(unsigned offset)noexcept{return cells[offset];}
    const Word& at(unsigned offset)const noexcept{return cells[offset];}
    Word& readX(unsigned offset)noexcept{return cells[offset];}
    Word& readY(unsigned offset)noexcept{return cells[offset];}
    const Word& readX(unsigned offset)const noexcept{return cells[offset];}
    const Word& readY(unsigned offset)const noexcept{return cells[offset];}
    bool valid()const noexcept {for(auto value:cells)if(!word(value))return false;return true;}
};
class ExpandedPool final {
public:
    static constexpr unsigned count=55,base=0x45c80,stride=0x3b;
    static constexpr unsigned address(unsigned index)noexcept{return base+index*stride;}
    static std::optional<unsigned> fromAddress(unsigned pointer)noexcept {
        if(pointer<base||pointer>=base+count*stride||(pointer-base)%stride)return {};
        return (pointer-base)/stride;
    }
    bool initialize(const Expanded& originalTemplate)noexcept {
        if(!originalTemplate.valid())return false;
        for(unsigned i=0;i<count;++i){slots_[i]=originalTemplate;slots_[i].at(0x32)=0x50+Word(i*0x32);}
        initialized_=true;return true;
    }
    Expanded& slot(unsigned index)noexcept{return slots_[index];}
    const Expanded& slot(unsigned index)const noexcept{return slots_[index];}
    bool initialized()const noexcept{return initialized_;}
private:
    std::array<Expanded,count> slots_{};bool initialized_=false;
};
// P56046/P56052, temporary rebuilt PHYSICAL voice only. The original100
// external words are interleaved X,Y for50 internal L-memory cells.
struct PhysicalWorkingCopy {std::array<Word,50> x{},y{};};
inline std::optional<PhysicalWorkingCopy> unpackPhysical(const std::array<Word,100>& external)noexcept {
    PhysicalWorkingCopy copy;
    for(unsigned i=0;i<50;++i){if(!word(external[2*i])||!word(external[2*i+1]))return {};
        copy.x[i]=external[2*i];copy.y[i]=external[2*i+1];}
    return copy;
}
inline std::optional<std::array<Word,100>> packPhysical(const PhysicalWorkingCopy& copy)noexcept {
    std::array<Word,100> external{};
    for(unsigned i=0;i<50;++i){if(!word(copy.x[i])||!word(copy.y[i]))return {};
        external[2*i]=copy.x[i];external[2*i+1]=copy.y[i];}
    return external;
}
struct Resources {
    EnvelopeTables envelope;
    std::array<std::array<amp_envelope::Descriptor,6>,4> ordinary{};
    std::array<amp_envelope::Descriptor,8> shared{};
    bool valid()const noexcept {
        if(!envelope.hasSustainSlope)return false;
        for(auto v:envelope.attack)if(v<0||v>0x7fffff)return false;
        for(auto v:envelope.decay)if(v<0||v>0x7fffff)return false;
        for(auto v:envelope.sustain)if(v<0||v>0x7fffff)return false;
        for(const auto& bank:ordinary)for(auto d:bank)if(!word(d.coefficient)||!word(d.target))return false;
        for(auto d:shared)if(!word(d.coefficient)||!word(d.target))return false;
        return true;
    }
    static constexpr unsigned byteSize=32+167*3;
    static std::optional<Resources> parse(const std::uint8_t* bytes,std::size_t size)noexcept {
        if(!bytes||size!=byteSize)return {};
        constexpr dsp_lab::WordFormat h{4,32,dsp_lab::ByteOrder::little};
        constexpr std::array<unsigned,8> expected{{0x4f435056,1,33,37,33,4,6,8}};
        for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(bytes,32,i,h)!=expected[i])return {};
        constexpr dsp_lab::WordFormat f{3,24,dsp_lab::ByteOrder::little};
        unsigned index=0;const auto get=[&](){return Word(dsp_lab::sign_extend(dsp_lab::read_unsigned_word(bytes+32,size-32,index++,f),24));};
        Resources r;r.envelope.hasSustainSlope=true;
        for(auto& v:r.envelope.attack)v=get();for(auto& v:r.envelope.decay)v=get();for(auto& v:r.envelope.sustain)v=get();
        for(auto& bank:r.ordinary)for(auto& d:bank){d.coefficient=get();d.target=get();}
        for(auto& d:r.shared){d.coefficient=get();d.target=get();}
        if(!r.valid())return {};return r;
    }
};
// Ephemeral decoded-table view. Canonical callers provide a live-word view
// with the same lookup contract; bootstrap authentication remains unchanged.
struct EnvelopeResourceView {
    const Resources* resources=nullptr;
    std::optional<std::int64_t> lookup(unsigned kind,std::uint64_t numerator,unsigned denominator)const noexcept {
        if(!resources||!denominator)return {};
        const auto span=std::uint64_t(262144)*denominator;
        const auto index=unsigned(numerator/span);
        const auto fraction=Word((numerator%span)*(8388608/span));
        const auto interpolate=[&](const auto& table)->std::optional<std::int64_t>{
            if(index+1>=table.size())return {};
            return rt::interpolateSigned24Accumulator(table[index],table[index+1],fraction);
        };
        if(kind==0)return interpolate(resources->envelope.attack);
        if(kind==1)return interpolate(resources->envelope.decay);
        if(kind==2)return interpolate(resources->envelope.sustain);
        return {};
    }
};
struct Receiver {unsigned ordinal,bank,stage;std::uint32_t callback;};
inline constexpr std::array<Receiver,20> receivers{{
    {54,1,0,0x4f40c},{55,1,1,0x4f4a5},{56,1,2,0x4f4a8},{57,1,3,0x4f4b4},{58,1,4,0x4f4b8},
    {59,0,0,0x4f400},{60,0,1,0x4f43f},{61,0,2,0x4f447},{62,0,3,0x4f451},{63,0,4,0x4f49d},
    {336,2,0,0x4f41d},{337,2,1,0x4f4bf},{338,2,2,0x4f4c2},{339,2,3,0x4f4ce},{340,2,4,0x4f4d0},
    {341,3,0,0x4f42e},{342,3,1,0x4f4d5},{343,3,2,0x4f4d8},{344,3,3,0x4f4e4},{345,3,4,0x4f4e6}
}};
inline const Receiver* receiver(unsigned ordinal)noexcept {for(const auto& r:receivers)if(r.ordinal==ordinal)return &r;return nullptr;}
struct Globals {Word rate484B5=0,notification481AA=0,revision55FE4=0;
    // ONE executing-DSP bank, shared even by retained old/new program parts.
    std::array<amp_envelope::Descriptor,8> shared{};};
// Bind actual stable source states and physical Xvoice2C identities. No source
// state is copied or inferred from native allocation/note-off state.
struct Voices {std::array<source_owner::State*,55> state{};std::array<std::uint32_t,55> part{};};
enum class Status {applied,uninitialized,unsupportedReceiver,missingMetadata,receiverMismatch,invalidInput,missingVoiceState};
class EnvelopeOwner final {
public:
    bool initialize(const Resources& original,std::uint32_t actualPart,Word actualSlope94,Word actualRelease94)noexcept {
        if(!original.valid()||actualPart<0x40||actualPart>0xffffc0||!word(actualSlope94)||!word(actualRelease94))return false;
        resources_=original;part_=actualPart;ordinary_=original.ordinary;
        filterSlope94_=actualSlope94;filterRelease94_=actualRelease94;initialized_=true;return true;
    }
    // Actual DISPATCHED original Q16 word in ordinary SR0. Queue/working
    // replay owns when this runs; authored pending targets must not call it.
    Status receive(unsigned ordinal,Word rawQ16,const ti2_control_receivers::Metadata& metadata,
                   Globals& global,Voices& voices)noexcept {
        return receiveWith(ordinal,rawQ16,metadata,global,voices,EnvelopeResourceView{&resources_});
    }
    template<class ResourceView> Status receiveWith(unsigned ordinal,Word rawQ16,const ti2_control_receivers::Metadata& metadata,
                   Globals& global,Voices& voices,const ResourceView& resourceView)noexcept {
        if(!initialized_)return Status::uninitialized;
        const auto* r=receiver(ordinal);if(!r)return Status::unsupportedReceiver;
        if(!metadata.valid())return Status::missingMetadata;
        const auto binding=metadata.binding(ordinal);if(!binding||binding->callback!=r->callback)return Status::receiverMismatch;
        if(rawQ16<0||rawQ16>0x7fffff||global.rate484B5<0||!word(global.rate484B5)||
           !word(global.notification481AA)||!word(global.revision55FE4))return Status::invalidInput;
        if(r->stage==2)for(unsigned i=0;i<55;++i){
            if(voices.part[i]>0xffffffu)return Status::invalidInput;
            if(voices.part[i]==part_&&!voices.state[i])return Status::missingVoiceState;
        }
        for(auto d:global.shared)if(!word(d.coefficient)||!word(d.target))return Status::invalidInput;
        auto bank=ordinary_[r->bank];auto shared=global.shared;auto g=global;
        const auto lookup=[&](unsigned kind,std::uint64_t numerator,unsigned denominator){
            return resourceView.lookup(kind,numerator,denominator);
        };
        constexpr auto unit=std::int64_t{1}<<24;
        const auto falling=[&](Word raw,unsigned numerator=1,unsigned denominator=1)->std::optional<Word>{
            const auto value=lookup(1,std::uint64_t(raw)*numerator,denominator);
            return value?std::optional<Word>{transfer(*value)}:std::nullopt;
        };
        switch(r->stage) {
        case 0:
            if(r->bank==0) {
                const auto curve=lookup(0,unsigned(rawQ16),1);if(!curve)return Status::invalidInput;
                const auto value=transfer(*curve);
                bank[0].coefficient=transfer(4*std::int64_t(value)*g.rate484B5);g.notification481AA=value;
            } else {
                Word coefficient=0x7fffff;
                if(rawQ16){const auto value=falling(rawQ16);if(!value)return Status::invalidInput;const auto half=2*std::int64_t(*value)*g.rate484B5;
                    coefficient=transfer(half+std::int64_t(*value)*transfer(half));}
                bank[0].coefficient=coefficient;g.notification481AA=coefficient;
            }break;
        case 1:case 4: {
            const auto value=falling(rawQ16);if(!value)return Status::invalidInput;
            const auto coefficient=transfer(-4*std::int64_t(*value)*g.rate484B5);
            bank[r->stage==1?1:4].coefficient=coefficient;g.notification481AA=coefficient;
            break;}
        case 2: {
            const auto expanded=transfer(std::int64_t(rawQ16)*66052*256);
            if(r->bank)bank[1].target=transfer(std::int64_t(rawQ16)*66052*256+256*unit);
            else {const auto value=lookup(2,unsigned(expanded),1);if(!value)return Status::invalidInput;
                bank[1].target=transfer(rt::detail::floorShiftI64<1>(*value)+std::int64_t(expanded)*8388608+256*unit);}
            g.notification481AA=256;
            g.revision55FE4=transfer((std::int64_t(g.revision55FE4)+0x201)*unit);
            break;}
        case 3: {
            Word coefficient=0;
            if(rawQ16!=0x400000) {
                const bool low=rawQ16<0x400000;const auto distance=low?rawQ16:0x800000-rawQ16;
                const auto value=falling(distance,9,4);if(!value)return Status::invalidInput;
                coefficient=transfer(std::int64_t(*value)*g.rate484B5*(low?-2:1));
                bank[2].target=low?0x100:0x7f0000;
            }
            bank[2].coefficient=coefficient;g.notification481AA=0x400000;
            break;}
        default:return Status::unsupportedReceiver;
        }
        if(r->stage==2||r->stage==3) {
            // Actual common B16/B18 descriptors, shared by ALL four envelopes.
            shared[6]=bank[2];shared[4]={bank[2].coefficient>0?-0x1000:0x800,bank[1].target};
        }
        ordinary_[r->bank]=bank;g.shared=shared;global=g;
        if(ordinal==57)filterSlope94_=rawQ16;if(ordinal==58)filterRelease94_=rawQ16;
        if(r->stage==2)for(unsigned i=0;i<55;++i)if(voices.part[i]==part_) {
            auto& state=voices.state[i]->envelopes[r->bank];
            const auto pointer=state.envelope.stage;
            if(pointer==part_ - 0x3e + 6*r->bank||(pointer>=0xb16&&pointer<=0xb19))state.envelope.stage=0xb16;
        }
        return Status::applied;
    }
    bool bind(source_owner::Part& actual,const Globals& global)const noexcept {
        if(!initialized_||actual.originalR1!=part_)return false;
        for(auto d:global.shared)if(!word(d.coefficient)||!word(d.target))return false;
        for(unsigned i=0;i<4;++i){actual.envelopes[i].partR1=part_+6*i;
            actual.envelopes[i].ordinary=ordinary_[i];actual.envelopes[i].internal=global.shared;}
        return true;
    }
    const auto& ordinary()const noexcept{return ordinary_;}
    Word filterSlope94()const noexcept{return filterSlope94_;}
    Word filterRelease94()const noexcept{return filterRelease94_;}
    std::uint32_t part()const noexcept{return part_;}
private:
    bool initialized_=false;std::uint32_t part_=0;Resources resources_{};
    std::array<std::array<amp_envelope::Descriptor,6>,4> ordinary_{};
    Word filterSlope94_=0,filterRelease94_=0;
};
// Literal logical snapshot of an ORIGINAL part, from offset-$40 through+$128.
// External Xpart/Ypart are disjoint consecutive $169-word backing segments;
// they are NOT the expanded record's shared X/Y aliases. Snapshot publication
// is explicit and never creates a second authoritative mutable part owner.
struct PartSnapshot {
    static constexpr unsigned count=0x169;
    std::uint32_t originalR1=0;
    std::array<Word,count> x{},y{};
    const Word& readX(int offset)const noexcept{return x[unsigned(offset+0x40)];}
    const Word& readY(int offset)const noexcept{return y[unsigned(offset+0x40)];}
    bool valid()const noexcept {
        if(originalR1<0x40||originalR1>0xffffc0)return false;
        for(auto v:x)if(!word(v))return false;for(auto v:y)if(!word(v))return false;
        return true;
    }
    static std::optional<PartSnapshot> external(std::uint32_t r1,const std::array<Word,2*count>& backing)noexcept {
        if(r1<0x20040)return {};
        PartSnapshot p;p.originalR1=r1;
        for(unsigned i=0;i<count;++i){p.x[i]=backing[i];p.y[i]=backing[i+count];}
        if(!p.valid())return {};return p;
    }
};
inline bool publishEnvelopes(const EnvelopeOwner& owner,PartSnapshot& destination)noexcept {
    if(!destination.valid()||owner.part()!=destination.originalR1)return false;
    for(unsigned bank=0;bank<4;++bank)for(unsigned stage=0;stage<6;++stage) {
        const auto& d=owner.ordinary()[bank][stage];destination.x[6*bank+stage]=d.coefficient;
        destination.y[6*bank+stage]=d.target;
    }
    destination.x[0x40+0x94]=owner.filterSlope94();destination.y[0x40+0x94]=owner.filterRelease94();return true;
}
inline std::optional<source_owner::Part> sourcePart(const PartSnapshot& actual,
        const std::array<amp_envelope::Descriptor,8>& actualShared)noexcept {
    if(!actual.valid())return {};
    for(auto d:actualShared)if(!word(d.coefficient)||!word(d.target))return {};
    source_owner::Part p;p.originalR1=actual.originalR1;
    for(unsigned bank=0;bank<4;++bank){auto& d=p.envelopes[bank];d.partR1=p.originalR1+6*bank;
        for(unsigned i=0;i<6;++i)d.ordinary[i]={actual.x[6*bank+i],actual.y[6*bank+i]};
        d.internal=actualShared;}
    for(unsigned i=0;i<3;++i){const int base=std::array<int,3>{{-0x27,-0x1f,-0x17}}[i];auto& d=p.lfos[i];
        d.rate=actual.readX(base);d.waveform=std::uint32_t(actual.readX(base+1))&0xffffffu;
        d.contour=actual.readY(base);d.flags=std::uint32_t(actual.readY(base+1))&0xffffffu;
        d.offset=actual.readY(base+2);d.clock=actual.readY(base+3);}
    p.lfo3FadeCoefficient=actual.readX(-0x28);p.inputFollower=actual.readY(0x32);
    p.matrixEnabled=actual.readX(0xb2);p.lfo1Matrix=actual.readX(0xca);p.lfo2Matrix=actual.readX(0xcb);
    return p;
}
struct FilterVisitWords {source_owner::Sources sources;Word physicalX2F=0,rateX484B7=0,globalX48163=0,globalYE=0;};
inline std::optional<filter_owner::Inputs> filterInputs(const PartSnapshot& part,const Expanded& expanded,
                                                      const FilterVisitWords& visit)noexcept {
    if(!part.valid()||!expanded.valid())return {};
    filter_owner::Inputs in;in.physicalX2F=visit.physicalX2F;in.globalY8=visit.sources.words[1];
    in.globalYB=visit.sources.words[4];in.globalYC=visit.sources.words[5];in.rateX484B7=visit.rateX484B7;
    in.globalX48163=visit.globalX48163;in.globalYE=visit.globalYE;
    in.partXMinusA=part.readX(-0xa);in.partX14=part.readX(0x14);in.partX15=part.readX(0x15);
    in.partX18=part.readX(0x18);in.partX1A=part.readX(0x1a);in.partX1B=part.readX(0x1b);
    in.partX1C=part.readX(0x1c);in.partX1D=part.readX(0x1d);in.partX1E=part.readX(0x1e);in.partX26=part.readX(0x26);
    in.ownerY14=part.readY(0x14);in.ownerY15=part.readY(0x15);in.ownerY18=part.readY(0x18);
    in.ownerY1A=part.readY(0x1a);in.ownerY1B=part.readY(0x1b);in.ownerY1C=part.readY(0x1c);
    in.scale11=expanded.at(0x11);in.offset11=expanded.at(0x12);in.scale13=expanded.at(0x13);in.offset13=expanded.at(0x14);
    in.partX1F=std::uint32_t(part.readX(0x1f))&0xffffffu;in.partX20=std::uint32_t(part.readX(0x20))&0xffffffu;
    in.partX21=std::uint32_t(part.readX(0x21))&0xffffffu;in.partX22=std::uint32_t(part.readX(0x22))&0xffffffu;
    in.ownerY1F=std::uint32_t(part.readY(0x1f))&0xffffffu;in.ownerY20=std::uint32_t(part.readY(0x20))&0xffffffu;
    in.ownerY21=std::uint32_t(part.readY(0x21))&0xffffffu;
    if(!filter_owner::valid(in))return {};return in;
}
inline bool initializeFilter(Expanded& actual,const filter_owner::Initialization& original)noexcept {
    if(!actual.valid())return false;
    filter_owner::InitialState s;std::copy_n(actual.cells.begin()+0x11,14,s.expandedX11.begin());
    if(!filter_owner::initialize(s,original))return false;
    std::copy(s.expandedX11.begin(),s.expandedX11.end(),actual.cells.begin()+0x11);return true;
}
} // namespace virion::ti2::part_control
