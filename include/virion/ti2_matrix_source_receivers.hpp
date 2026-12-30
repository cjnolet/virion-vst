#pragma once
#include "ti2_matrix_primary_receivers.hpp"
#include "ti2_lfo_control_owner.hpp"

namespace virion::ti2::matrix_source_receivers {
using Word=std::int32_t;
namespace pc=part_control;
struct Resources {
    primary_receivers::Resources primary;
    lfo_control::Resources lfo;
    pc::Resources envelope;
    bool valid()const noexcept{return primary.valid()&&lfo.valid()&&envelope.valid();}
};
struct Globals {
    Word rate484B5=0,notification481AA=0,key4923A=0,tempoHi53EB7=0,tempoLo53EB8=0;
    std::array<amp_envelope::Descriptor,8> shared{};
    bool valid()const noexcept {
        if(rate484B5<0)return false;
        for(auto v:{rate484B5,notification481AA,key4923A,tempoHi53EB7,tempoLo53EB8})if(!pc::word(v))return false;
        for(auto d:shared)if(!pc::word(d.coefficient)||!pc::word(d.target))return false;
        return true;
    }
};
// Exact projection of the actual first21 X/Y cells in a physical voice row.
// Temporary source views never become a second persistent owner.
inline source_owner::State readSources(const pc::PhysicalWorkingCopy& row)noexcept {
    source_owner::State s;
    constexpr auto unit=std::int64_t{1}<<24;
    for(unsigned i=0;i<4;++i) {
        auto& e=s.envelopes[i];const auto at=3*i;
        e.envelope.level48=std::int64_t(row.x[at])*unit+(std::uint32_t(row.y[at])&0xffffffu);
        e.envelope.stage=std::uint32_t(row.x[at+1])&0xffffffu;e.marker=row.y[at+1];
        e.timer48=std::int64_t(row.x[at+2])*unit+(std::uint32_t(row.y[at+2])&0xffffffu);
    }
    for(unsigned i=0;i<3;++i) {
        auto& l=s.lfos[i];const auto at=12+3*i;
        l.rateBasis=row.x[at];l.unusedY0=row.y[at];l.phase=row.x[at+1];l.phaseHistory=row.y[at+1];
        l.waveHistory=row.x[at+2];l.randomHistory=row.y[at+2];
    }
    return s;
}
inline void writeSources(pc::PhysicalWorkingCopy& row,const source_owner::State& s)noexcept {
    const auto low=[](std::int64_t v){return Word(dsp_lab::sign_extend(std::uint64_t(v)&0xffffffu,24));};
    for(unsigned i=0;i<4;++i) {
        const auto& e=s.envelopes[i];const auto at=3*i;
        row.x[at]=Word(dsp_lab::runtime::detail::floorShiftI64<24>(e.envelope.level48));row.y[at]=low(e.envelope.level48);
        row.x[at+1]=low(e.envelope.stage);row.y[at+1]=e.marker;
        row.x[at+2]=Word(dsp_lab::runtime::detail::floorShiftI64<24>(e.timer48));row.y[at+2]=low(e.timer48);
    }
    for(unsigned i=0;i<3;++i) {
        const auto& l=s.lfos[i];const auto at=12+3*i;
        row.x[at]=l.rateBasis;row.y[at]=l.unusedY0;row.x[at+1]=l.phase;row.y[at+1]=l.phaseHistory;
        row.x[at+2]=l.waveHistory;row.y[at+2]=l.randomHistory;
    }
}
// Canonical55-row receiver owner. The already qualified primary destinations,
// LFO destinations and envelope destinations all mutate these same rows.
// No persistent pointers survive a transaction copy.
class Receiver final {
public:
    static constexpr bool ownsSourceRows=true;
    bool initialize(const Resources& resources,const ti2_control_receivers::Metadata& metadata,
                    const matrix_primary::Physical& actual,const Globals& globals)noexcept {
        if(!resources.valid()||!metadata.valid()||!actual.valid()||!globals.valid())return false;
        lfo_control::Owner lfo;if(!lfo.initialize(resources.lfo))return false;
        primary_receivers::Owner primary;if(!primary.initialize(resources.primary))return false;
        resources_=resources;metadata_=metadata;physical_=actual;globals_=globals;
        lfo_=lfo;primary_=primary;initialized_=true;return true;
    }
    bool initialized()const noexcept{return initialized_;}
    const matrix_primary::Physical& physical()const noexcept{return physical_;}
    const Globals& globals()const noexcept{return globals_;}
    bool operator()(const matrix_words::Publication& publication,pc::PartSnapshot& part,
                    pc::Expanded& expanded,matrix_words::Globals& matrixGlobals,
                    matrix_words::SourceWords& sources)noexcept {
        return applyWith(publication,part,expanded,matrixGlobals,sources,
            primary_receivers::ResourceView{&resources_.primary},lfo_control::ResourceView{&resources_.lfo},pc::EnvelopeResourceView{&resources_.envelope});
    }
    template<class PrimaryView,class LfoView,class EnvelopeView>
    bool applyWith(const matrix_words::Publication& publication,pc::PartSnapshot& part,
                    pc::Expanded&,matrix_words::Globals& matrixGlobals,matrix_words::SourceWords&,
                    const PrimaryView& primaryView,const LfoView& lfoView,const EnvelopeView& envelopeView)noexcept {
        if(!initialized_||!matrixGlobals.valid()||part.originalR1<0x40)return false;
        const auto ordinal=ti2_control_receivers::Metadata::ordinal(publication.descriptor);
        if(!ordinal)return false;
        const auto binding=metadata_.binding(*ordinal);
        if(!binding||binding->descriptor!=publication.descriptor)return false;
        if(primary_receivers::receiver(*ordinal)) {
            primary_receivers::Globals g{physical_.interpolationY4847A,matrixGlobals.revision55FE4,physical_.count};
            primary_receivers::Voices views;
            for(unsigned i=0;i<55;++i){views.physical[i]=&physical_.rows[i];views.part[i]=std::uint32_t(physical_.rows[i].x[0x2c])&0xffffffu;}
            if(primary_.receiveWith(*ordinal,publication.coordinate,metadata_,part,g,views,primaryView,publication.accumulatorWord)!=primary_receivers::Status::applied)return false;
            physical_.interpolationY4847A=g.interpolationY4847A;matrixGlobals.revision55FE4=g.revision55FE4;return true;
        }
        const auto* lfo=lfo_control::receiver(*ordinal);const auto* envelope=pc::receiver(*ordinal);
        if(!lfo&&!envelope)return false;
        std::array<source_owner::State,55> states;pc::Voices views;
        for(unsigned i=0;i<55;++i){states[i]=readSources(physical_.rows[i]);views.state[i]=&states[i];views.part[i]=std::uint32_t(physical_.rows[i].x[0x2c])&0xffffffu;}
        if(lfo) {
            lfo_control::Globals g{globals_.rate484B5,globals_.notification481AA,globals_.key4923A,
                                  globals_.tempoHi53EB7,globals_.tempoLo53EB8,physical_.count};
            if(lfo_.receiveWith(*ordinal,publication.coordinate,metadata_,part,g,views,lfoView,publication.accumulatorWord)!=lfo_control::Status::applied)return false;
            globals_.notification481AA=g.notification481AA;
            // P4F674 restores R4 before interpolation in ordinary mode;
            // P4F681 interpolates first in envelope mode, then restores it.
            if(lfo->law==0||lfo->law==3||lfo->law==4||lfo->law==5||lfo->law==8)
                physical_.interpolationY4847A=Word(part.originalR1+(part.originalR1>=0x4000?0x169:0)+
                    (lfo->law!=8&&(part.readY(-0x26+8*int(lfo->lane))&0x20000)?8*lfo->lane:0));
        } else {
            auto resources=resources_.envelope;
            for(unsigned b=0;b<4;++b)for(unsigned stage=0;stage<6;++stage)
                resources.ordinary[b][stage]={part.x[6*b+stage],part.y[6*b+stage]};
            resources.shared=globals_.shared;
            pc::EnvelopeOwner owner;
            if(!owner.initialize(resources,part.originalR1,part.readX(0x94),part.readY(0x94)))return false;
            pc::Globals g{globals_.rate484B5,globals_.notification481AA,matrixGlobals.revision55FE4,globals_.shared};
            if(owner.receiveWith(*ordinal,publication.coordinate,metadata_,g,views,envelopeView)!=pc::Status::applied||!pc::publishEnvelopes(owner,part))return false;
            globals_.notification481AA=g.notification481AA;globals_.shared=g.shared;matrixGlobals.revision55FE4=g.revision55FE4;
            // Attack callbacks1..3 use the base R4 without a bank shift;
            // decay/slope/release shift R4 by the original six-cell bank.
            const bool lookup=envelope->stage==1||envelope->stage==4||
                (envelope->stage==0&&(envelope->bank==0||publication.coordinate))||
                (envelope->stage==2&&envelope->bank==0)||(envelope->stage==3&&publication.coordinate!=0x400000);
            if(lookup)physical_.interpolationY4847A=Word(part.originalR1+(part.originalR1>=0x4000?0x169:0)+(envelope->stage==0?0:6*envelope->bank));
        }
        for(unsigned i=0;i<55;++i)writeSources(physical_.rows[i],states[i]);
        return true;
    }
    // P5648D continuation on the SAME canonical row used by destination scans.
    // Source service publishes its state into the staged row before callbacks;
    // a callback's phase clear or sustain retarget therefore survives commit.
    std::optional<source_owner::Sources> serviceSources(unsigned physicalIndex,unsigned shift,
            const lfo_words::Resources& waveResources,pc::PartSnapshot& actual,pc::Expanded& expanded,
            matrix_words::Globals& matrixGlobals,const matrix_words::Inputs& input,
            const matrix_words::Resources& matrixResources,
            const source_owner::ClockInputs* clock=nullptr)noexcept {
        if(!initialized_||actual.originalR1<0x40||physicalIndex>=physical_.count||
           (std::uint32_t(physical_.rows[physicalIndex].x[0x2c])&0xffffffu)!=actual.originalR1)return {};
        auto next=*this;auto part=actual;auto ex=expanded;auto global=matrixGlobals;
        auto sourcePart=pc::sourcePart(part,next.globals_.shared);if(!sourcePart)return {};
        sourcePart->matrixEnabled=sourcePart->lfo1Matrix=sourcePart->lfo2Matrix=0;
        auto state=readSources(next.physical_.rows[physicalIndex]);
        const auto source=source_owner::service(state,*sourcePart,shift,waveResources,clock);if(!source)return {};
        writeSources(next.physical_.rows[physicalIndex],state);
        // P1D6 positions R4 at each actual LFO descriptor. Only callbacks that
        // execute P1A8 publish interpolation scratch; custom X-atlas lookup does
        // not use that helper. Include a clock-retrigger's preceding dispatch.
        for(unsigned lane=0;lane<3;++lane) {
            const auto& descriptor=sourcePart->lfos[lane];
            bool interpolated=false;
            if(descriptor.clock&&clock&&clock->descriptors[lane].countdown==0&&
               clock->service.executingR6==0xc00&&!(descriptor.flags&0x10000u)) {
                auto initial=descriptor;initial.contour=0xc00;
                interpolated=interpolates(initial,-8388608);
            }
            const auto phase=lfo_words::wrap(std::int64_t(state.lfos[lane].phase)+descriptor.offset);
            if(interpolated||interpolates(descriptor,phase))
                next.physical_.interpolationY4847A=Word(part.originalR1+(part.originalR1>=0x4000?0x169:0)-0x27+8*lane);
        }
        auto values=*source;
        if(matrix_words::service(part,ex,global,values.words,input,matrixResources,next)!=matrix_words::Status::applied)return {};
        actual=part;expanded=ex;matrixGlobals=global;*this=next;return values;
    }
private:
    static bool interpolates(const lfo_words::Descriptor& descriptor,Word phase)noexcept {
        if(descriptor.waveform==0x4f525)return true;
        if(descriptor.waveform==0x4f4eb)return descriptor.contour!=0x400000;
        if(descriptor.waveform==0x334)return std::int64_t(phase)+0x800000!=2*std::int64_t(descriptor.contour);
        return false;
    }
    bool initialized_=false;Resources resources_{};ti2_control_receivers::Metadata metadata_{};
    primary_receivers::Owner primary_{};lfo_control::Owner lfo_{};
    matrix_primary::Physical physical_{};Globals globals_{};
};
} // namespace virion::ti2::matrix_source_receivers
