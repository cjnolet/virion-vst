#pragma once
#include "ti2_filter_routing_words.hpp"
#include <optional>

namespace virion::ti2::filter_owner {
using Word=std::int32_t;
namespace rt=dsp_lab::runtime;
inline constexpr std::int64_t unit=std::int64_t{1}<<24;
inline Word transfer(std::int64_t a)noexcept{return rt::floorShiftClampI64x2<24,24>({a,0})[0];}
// Literal original owner inputs, not normalized knobs. P938 and P98D read
// distinct Xpart/Yexpanded coordinates. The caller must supply the actual
// dispatched words and matrix/voice source values at the original visit.
struct Inputs {
    Word physicalX2F=0,globalY8=0,globalYB=0,globalYC=0,rateX484B7=0;
    Word partXMinusA=0,partX14=0,partX15=0,partX18=0,partX1A=0;
    Word partX1B=0,partX1C=0,partX1D=0,partX1E=0,partX26=0;
    Word ownerY14=0,ownerY15=0,ownerY18=0,ownerY1A=0,ownerY1B=0,ownerY1C=0;
    Word scale11=0,offset11=0,scale13=0,offset13=0;
    Word globalX48163=0,globalYE=0;
    std::uint32_t partX1F=0,partX20=0,partX21=0,partX22=0;
    std::uint32_t ownerY1F=0,ownerY20=0,ownerY21=0;
};
// P4FE9A writes ORIGINAL expanded X11..X1E. Ordinary services later read
// X11/X13 scale but Y12/Y14 offset; their X-to-Y working-copy owner is distinct.
struct Initialization {
    Word registerY0=0,registerY1=0,ownerY19=0,ownerY22=0,partXMinus8=0,
         ownerY15=0,partX19=0,ownerY14=0,triggerX49238=0;
};
struct InitialState {std::array<Word,14> expandedX11{};};
inline bool initialize(InitialState& state,const Initialization& in)noexcept {
    for(auto w:{in.registerY0,in.registerY1,in.ownerY19,in.ownerY22,in.partXMinus8,
        in.ownerY15,in.partX19,in.ownerY14,in.triggerX49238})if(!filter_routing::word(w))return false;
    for(auto w:state.expandedX11)if(!filter_routing::word(w))return false;
    auto next=state;
    for(unsigned second=0;second<2;++second) {
        const auto depth=second?in.partX19:in.ownerY19;
        auto a=std::int64_t(0x7f0000-(depth>=0?depth:0))*unit+
            2*std::int64_t(in.registerY0)*depth;
        const auto note=transfer(std::int64_t(in.registerY1-in.ownerY22)*unit+
            std::int64_t(in.partXMinus8)*8388608);
        const auto b=4*std::int64_t(second?in.ownerY14:in.ownerY15)*note;
        next.expandedX11[2*second]=transfer(a);
        next.expandedX11[2*second+1]=transfer(b);
    }
    if(in.triggerX49238>0)std::fill(next.expandedX11.begin()+4,next.expandedX11.end(),0);
    state=next;return true;
}
struct Output {
    Word cutoff=0,resonance=0,gain=0,source=0,stageGain=0;
    std::uint32_t shapeCallback=0,sourceCallback=0;
    filter_routing::Coefficients coefficients{};
};
struct Profiles {std::array<filter_routing::Profile,3> rows{};};
enum class Status {applied,invalidInput,unsupportedGenerator,unsupportedSource,unsupportedGainTable,unsupportedProfile,unsupportedCoordinate};
struct Result {Status status=Status::invalidInput;Output output{};};
inline bool valid(const Inputs& in)noexcept {
    for(auto w:{in.physicalX2F,in.globalY8,in.globalYB,in.globalYC,in.rateX484B7,
        in.partXMinusA,in.partX14,in.partX15,in.partX18,in.partX1A,in.partX1B,in.partX1C,in.partX1D,in.partX1E,in.partX26,
        in.ownerY14,in.ownerY15,in.ownerY18,in.ownerY1A,in.ownerY1B,in.ownerY1C,
        in.scale11,in.offset11,in.scale13,in.offset13,in.globalX48163,in.globalYE})if(!filter_routing::word(w))return false;
    return true;
}
inline std::optional<FilterShape> shape(std::uint32_t callback)noexcept {
    switch(callback){case 0xa58:return FilterShape::lowpass;case 0xa6b:return FilterShape::highpass;
        case 0xa7f:return FilterShape::bandpass;case 0x50238:return FilterShape::notch;default:return {};}
}
inline std::optional<unsigned> gainTable(std::uint32_t address)noexcept {
    switch(address){case 0x46af4:return 0;case 0x46afd:return 1;case 0x46b06:return 2;case 0x46b0f:return 3;default:return {};}
}
inline bool source(std::uint32_t callback,bool second)noexcept {
    return second?(callback==0xaf1||callback==0xb2b||callback==0x5021d):
        (callback==0xa92||callback==0xa91||callback==0xac5||callback==0x50201);
}
inline Word gainLookup(const FilterTables& tables,unsigned row,Word resonance)noexcept {
    const unsigned index=unsigned(resonance)>>20;const auto fraction=unsigned(resonance)&0xfffff;
    const auto& values=tables.gain[row];
    return rt::floorShiftClampI64x2<20,24>({std::int64_t(values[index])*1048576+
        std::int64_t(values[index+1]-values[index])*fraction,0})[0];
}
inline Word cutoff(const Inputs& in,bool second)noexcept {
    const auto env=transfer(2*std::int64_t(in.globalY8)*(second?in.ownerY18:in.partX18));
    auto a=std::int64_t(second?in.partX15:in.partX14)*unit+
        2*std::int64_t(second?in.scale11:in.scale13)*env+
        std::int64_t(second?in.offset11:in.offset13)*unit+
        4*std::int64_t(second?in.ownerY15:in.ownerY14)*in.partXMinusA+
        2*std::int64_t(in.globalYC)*(second?in.ownerY1A:in.partX1A)+
        4*std::int64_t(in.rateX484B7)*0x44a000;
    a=std::max<std::int64_t>(0,a);
    return transfer(0x100*unit+2*std::int64_t(transfer(a))*0x1e00);
}
inline Word resonance(const Inputs& in,bool second)noexcept {
    const auto a=std::int64_t(second?in.ownerY1B:in.partX1B)*unit+
        2*std::int64_t(in.physicalX2F)*(second?in.ownerY1C:in.partX1C)+
        2*std::int64_t(in.globalYB)*in.partX1D;
    return transfer(std::max<std::int64_t>(0,a));
}
inline Result produce(const FilterTables& tables,const Profiles& profiles,
        const Inputs& in,bool second,const Output* actualFirst=nullptr)noexcept {
    if(!valid(in))return {};
    const auto generator=second?in.partX21:in.partX1F;
    const auto selectedShape=shape(generator);if(!selectedShape)return {Status::unsupportedGenerator,{}};
    const auto callback=second?in.partX22:in.partX20;
    if(!source(callback,second))return {Status::unsupportedSource,{}};
    const auto tableAddress=second?in.ownerY21:in.ownerY1F;
    const auto gainRow=gainTable(tableAddress);if(!gainRow)return {Status::unsupportedGainTable,{}};
    Output o;o.shapeCallback=generator;o.sourceCallback=callback;o.stageGain=in.globalYE;
    o.cutoff=cutoff(in,second);o.resonance=resonance(in,second);
    auto gainResonance=o.resonance;Word mixGain=0x7fffff;
    if(second) {
        if(in.partX1F==0x4ffd2)return {Status::unsupportedGenerator,{}};
        if(callback==0xaf1&&!in.globalX48163) {
            if(!actualFirst||actualFirst->cutoff<0||actualFirst->cutoff>7935||actualFirst->resonance<0)return {Status::invalidInput,{}};
            auto separation=std::abs(o.cutoff-actualFirst->cutoff)-128;
            if(in.partX20==0xac5)separation-=128;
            if(separation<=0) {
                const auto tilt=std::int64_t(separation)*24576;
                const auto reduced=transfer(2*std::int64_t(o.resonance)*tilt);
                o.resonance=transfer(std::int64_t(o.resonance)*unit+2*std::int64_t(reduced)*actualFirst->resonance);
                if(in.partX21==0xa7f)gainResonance=o.resonance;
            }
        }
        unsigned profile=3;
        switch(in.ownerY20){case 0xb3a:profile=0;break;case 0xb3d:profile=1;break;case 0xb40:profile=2;break;default:break;}
        if(profile==3)return {Status::unsupportedProfile,{}};
        const auto mix=filter_routing::mixControls(profiles.rows[profile],in.partX1E);
        o.source=mix.source;mixGain=mix.coefficient;
        o.gain=transfer(2*std::int64_t(mixGain)*gainLookup(tables,*gainRow,gainResonance));
        if(callback!=0xaf1)o.gain=transfer(2*std::int64_t(o.gain)*0x7fffff);
        o.stageGain=gainResonance;
    } else {
        o.gain=transfer(2*std::int64_t(gainLookup(tables,*gainRow,gainResonance))*in.partX26);
        if(callback==0xac5) {
            o.resonance=transfer(2*std::int64_t(o.resonance)*0x500000);
            o.stageGain=o.gain;o.gain=tableAddress==0x46b0f?0x80000:0x7fffff;
        }
    }
    // A05's qualified existing recurrence domain; unknown out-of-domain owner
    // states do not silently clamp to the nearest native setting.
    if(o.cutoff<0||o.cutoff>7935||o.resonance<0||o.gain<0)return {Status::unsupportedCoordinate,{}};
    const auto c=filterSection(tables,unsigned(o.cutoff),o.resonance,o.gain,*selectedShape);
    o.coefficients={c[0],c[1],c[2],c[3],c[4]};return {Status::applied,o};
}
} // namespace virion::ti2::filter_owner
