#pragma once
#include "ti2_primary_saw_loop.hpp"
#include "ti2_primary_coupled_loop.hpp"
#include "ti2_quality_owner.hpp"
#include <array>
#include <optional>

namespace virion::ti2::primary_word {
using Word=std::int32_t;
inline bool word(Word v)noexcept{return v>=-8388608&&v<=8388607;}
// Borrowed, validated immutable original tables. Bind outside rendering and
// retain their lifetime; table mutation requires a newly bound resource epoch.
class Resources final {
public:
    static std::optional<Resources> bind(const OscillatorTables& tables,
            std::array<Word,6> pitchDescriptor)noexcept {
        constexpr std::array<Word,6> expected{{0x555555,0x469e0,0xffff,0x600000,0x46a04,18}};
        if(!tables.hasClassic||!tables.hasClassicPitch||pitchDescriptor!=expected||
           tables.classicSamples.size()<2||tables.classicSamples.size()>65536)return std::nullopt;
        for(auto v:tables.classicSamples)if(!word(v))return std::nullopt;
        for(auto v:tables.classicPitchPowers)if(v<=0||v>0x7fffff)return std::nullopt;
        for(auto v:tables.classicPitchShape)if(v<=0||v>0x7fffff)return std::nullopt;
        Resources result;result.tables_=&tables;result.descriptor_=pitchDescriptor;return result;
    }
    bool valid()const noexcept{return tables_!=nullptr;}
    const OscillatorTables& tables()const noexcept{return *tables_;}
    const std::array<Word,6>& descriptor()const noexcept{return descriptor_;}
private:
    const OscillatorTables* tables_=nullptr;
    std::array<Word,6> descriptor_{};
};
// Original physical X/Y:$50+i*$32 rows. The two spaces are independent here.
// These pointers address offsets $15..$25 inclusive of the caller's canonical
// row; they are never native Engine phases or normalized oscillator values.
struct Physical {
    Word* x15=nullptr;Word* y15=nullptr;
    static Physical row(std::array<Word,50>& x,std::array<Word,50>& y)noexcept {
        return {x.data()+0x15,y.data()+0x15};
    }
};
struct Cache {std::array<Word,12> x{},y{};}; // actual X/Y:B1C..B27
struct Globals {
    std::array<Word,28> y46A45{};
    Word priorYB1B=0,sourceSelectorE=0;
    Word xB1A=0,xB1B=0,yB1A=0; // actual ring/source-amplitude scratch projection
    bool firstDeferredArmed=false; // actual P4F864 JSR5C2 versus NOP
    std::optional<Word> rateX48167; // actual P4F7D2 coefficient, required by alternate output
};
struct Visit {
    unsigned frames55FD9=0,exponent55FDA=0,sourceR6=0xc00;
    Word unitY16=0;
    // Obtain from quality_owner::oscillatorCode(actual resources,state).
    std::optional<quality_owner::OscillatorCode> qualityCode;
    Word partTargetYD=0; // actual Y(R4+$D), P88C source-residual profile dispatch
    Word couplingMode=0x685; // original X(part+$9), internal FM patch family
    bool ringModulation=false; // actual P707/P70C instruction profile
    bool splitSources=false; // actual P61D split source/output instruction profile
};
// Borrowed immutable actual shared noise words atX4C000. The caller owns the
// complete canonical buffer and its service epoch; no local noise is generated.
struct NoiseInput {const std::array<Word,512>* words=nullptr;};
struct Result {unsigned frames=0,crossings=0,skips=0;bool silentGate=false,hasSplitOutput=false;std::array<Word,512> splitOutput{};};
enum class Status {applied,missingResource,invalidInput,unsupportedQuality,
    unsupportedWaveform,unsupportedCoupling,unavailableSourceAddress};
namespace detail {
struct Working {
    classic_setup::State state;
    Globals globals;
    std::array<Word,512> output{},splitOutput{};
    unsigned frames=0,exponent=0;
    bool valid=true;
    const NoiseInput* noise=nullptr;
};
struct Memory {
    Working& work;const Resources& resources;
    Word readX(int address)noexcept {
        if(address>=0x4c000&&unsigned(address-0x4c000)<work.frames&&work.noise&&work.noise->words)
            return (*work.noise->words)[unsigned(address-0x4c000)];
        if(address==0xb1a)return work.globals.xB1A;
        if(address==0xb1b)return work.globals.xB1B;
        if(address>=0x65&&address<=0x75)return work.state.voiceX[unsigned(address-0x65)];
        if(address>=0xb1c&&address<0xb28)return work.state.workX[unsigned(address-0xb1c)];
        const auto& samples=resources.tables().classicSamples;
        if(address>=0x40082&&unsigned(address-0x40082)<samples.size())return samples[unsigned(address-0x40082)];
        work.valid=false;return 0;
    }
    Word readY(int address)noexcept {
        if(address==0xb1a)return work.globals.yB1A;
        if(address==0xb1b)return work.globals.priorYB1B;
        if(address>=0x65&&address<=0x75)return work.state.voiceY[unsigned(address-0x65)];
        if(address>=0xb1c&&address<0xb28)return work.state.workY[unsigned(address-0xb1c)];
        if(address>=0xc00&&unsigned(address-0xc00)<work.frames)return work.output[unsigned(address-0xc00)];
        if(address>=0x469da&&address<0x469e0)return resources.descriptor()[unsigned(address-0x469da)];
        if(address>=0x469e0&&address<0x46a04)return resources.tables().classicPitchPowers[unsigned(address-0x469e0)];
        if(address>=0x46a04&&address<0x46a45)return resources.tables().classicPitchShape[unsigned(address-0x46a04)];
        if(address>=0x46a45&&address<=0x46a60)return work.globals.y46A45[unsigned(address-0x46a45)];
        if(address==0xe)return work.globals.sourceSelectorE;
        if(address==0x55fda)return Word(work.exponent);
        work.valid=false;return 0;
    }
    void writeX(int address,Word value)noexcept {
        if(address>=0xc00&&unsigned(address-0xc00)<work.frames)work.splitOutput[unsigned(address-0xc00)]=value;
        else if(address>=0x65&&address<=0x75)work.state.voiceX[unsigned(address-0x65)]=value;
        else if(address>=0xb1c&&address<0xb28)work.state.workX[unsigned(address-0xb1c)]=value;
        else work.valid=false;
    }
    void writeY(int address,Word value)noexcept {
        if(address>=0x65&&address<=0x75)work.state.voiceY[unsigned(address-0x65)]=value;
        else if(address>=0xb1c&&address<0xb28)work.state.workY[unsigned(address-0xb1c)]=value;
        else if(address>=0xc00&&unsigned(address-0xc00)<work.frames)work.output[unsigned(address-0xc00)]=value;
        else if(address>=0x46a45&&address<=0x46a60)work.globals.y46A45[unsigned(address-0x46a45)]=value;
        else if(address==0xe)work.globals.sourceSelectorE=value;
        else work.valid=false;
    }
};
// Maintained P4F84D semantic kernel, with original variable DO count rather
// than the historical 64-word adapter. No new waveform/filter approximation.
template<class MemoryView>struct SourceLoop final : classic_detail::SingleSawLoop<MemoryView> {
    using Base=classic_detail::SingleSawLoop<MemoryView>;
    using Base::Base;
    Word sourceMix=0;bool saw=false;
    void spectralPhaseSingle() {
        using namespace classic_detail;
        const auto before=this->crosses;
        Base::spectralPhaseSingle();
        if(this->crosses!=before)return;
        // P62E/P63F/P650 patch P4F878. The maintained historical single
        // kernel is the ADD profile. Retain the original complete accumulator
        // while selecting the other two exact residual arithmetic bodies.
        const I residue=this->y1,phase=this->X(this->r[5]);
        if(sourceMix==0)this->b=wrap(this->b-residue*Q-this->mul(residue,phase));
        else if(sourceMix>0) {
            this->a=std::abs(residue*Q);this->y1=classic_detail::word(this->a);
            this->b=wrap(this->b+this->mul(this->y1,phase));
        }
    }
    void sample() {
        using namespace classic_detail;
        const I old=classic_detail::word(this->b);this->b=this->x0*Q;
        this->X(this->r[0],old);this->y1=this->Y(this->r[5]);
        if(this->e){if(saw)this->sawPhaseSingle(sourceMix);else this->spectralPhaseSingle();}else ++this->skips;
        this->residualTail();const I output=classic_detail::word(this->a);
        this->a=this->X(this->r[3])*Q;this->Y(this->r[6]++,output);
    }
    void finish() {
        ++this->r[4];this->Y(this->r[0]+12,this->Y(this->r[4]));
        this->X(this->r[0]+14,this->Y(0xb20));this->Y(this->r[0]+14,this->Y(0xb23));
    }
    void render(unsigned frames) {for(unsigned i=0;i<frames;++i)sample();finish();}
};
using Loop=SourceLoop<Memory>;
} // detail
// Whole primary source vector before OSC3/noise and filters. The original
// caller supplies complete graph span64..512, not host callback partitioning.
// Accepted execution commits literal physical/cache/global words and output;
// rejection is atomic. No allocation, native gain, float conversion or I/O.
inline Status process(const Resources& resources,Physical physical,Cache& cache,
        Globals& globals,const Visit& visit,std::array<Word,512>& output,Result& result,
        const NoiseInput* noise=nullptr)noexcept {
    if(!resources.valid())return Status::missingResource;
    if(!physical.x15||!physical.y15||physical.x15==physical.y15||visit.sourceR6!=0xc00||
       visit.exponent55FDA<6||visit.exponent55FDA>9||visit.frames55FD9!=(1u<<visit.exponent55FDA)||visit.unitY16!=1||!word(visit.partTargetYD))return Status::invalidInput;
    if(!visit.qualityCode)return Status::unsupportedQuality;
    const bool alternate=*visit.qualityCode==quality_owner::OscillatorCode::alternate;
    if(!alternate&&*visit.qualityCode!=quality_owner::OscillatorCode::ordinary)return Status::unsupportedQuality;
    for(unsigned i=0;i<17;++i)if(!word(physical.x15[i])||!word(physical.y15[i]))return Status::invalidInput;
    for(auto v:cache.x)if(!word(v))return Status::invalidInput;
    for(auto v:cache.y)if(!word(v))return Status::invalidInput;
    for(auto v:globals.y46A45)if(!word(v))return Status::invalidInput;
    if(!word(globals.priorYB1B)||!word(globals.sourceSelectorE)||!word(globals.xB1A)||!word(globals.xB1B)||!word(globals.yB1A))return Status::invalidInput;
    const auto& g=globals.y46A45;
    if((g[0x46a50 - 0x46a45]!=0x559&&g[0x46a50 - 0x46a45]!=0x54a)||(g[0x46a51 - 0x46a45]!=0x564&&g[0x46a51 - 0x46a45]!=0x584))return Status::unsupportedWaveform;
    if(visit.couplingMode!=0x685&&visit.couplingMode!=0x6a0&&visit.couplingMode!=0x6aa&&visit.couplingMode!=0x6bc)return Status::unsupportedCoupling;
    const bool coupled=g[0x46a52 - 0x46a45]!=0;
    if(visit.splitSources&&(alternate||!coupled))return Status::unsupportedCoupling;
    const bool noiseFm=coupled&&visit.couplingMode==0x6bc&&g[0x46a4b - 0x46a45]!=0;
    if(noiseFm&&g[0x46a4c - 0x46a45]!=0x4b400)return Status::unsupportedCoupling;
    if(noiseFm) {
        if(!noise||!noise->words)return Status::missingResource;
        if(noise->words==&output)return Status::invalidInput;
        for(unsigned i=0;i<visit.frames55FD9;++i)if(!word((*noise->words)[i]))return Status::invalidInput;
    }
    if(alternate) {
        if(g[0x46a5c - 0x46a45]!=2||g[0x46a5d - 0x46a45]<64||g[0x46a5e - 0x46a45]!=0xc000)return Status::unsupportedQuality;
        if(!globals.rateX48167)return Status::missingResource;
        if(!word(*globals.rateX48167))return Status::invalidInput;
    } else if(g[0x46a5c - 0x46a45]<64||g[0x46a5d - 0x46a45]!=1||g[0x46a5e - 0x46a45]!=0)return Status::unsupportedQuality;
    detail::Working next;next.noise=noise;next.globals=globals;next.frames=visit.frames55FD9;next.exponent=visit.exponent55FDA;
    for(unsigned i=0;i<17;++i){next.state.voiceX[i]=physical.x15[i];next.state.voiceY[i]=physical.y15[i];}
    next.state.workX=cache.x;next.state.workY=cache.y;
    next.globals.y46A45[(alternate?0x46a5d:0x46a5c) - 0x46a45]=Word(visit.frames55FD9);
    detail::Memory memory{next,resources};detail::Loop loop(memory);
    const bool cold=next.globals.y46A45[0x46a4f - 0x46a45]!=0;
    loop.r={0x67,0xb20,0,0x6a,0xb1c,0x6a,0xc00,0};
    if(next.globals.y46A45[0x46a4f - 0x46a45]) {
        // P4F88A initializes BOTH actual source coefficient owners before
        // callback arming and the gate. Never manufacture cold histories.
        next.globals.y46A45[0x46a4f - 0x46a45]=0;
        next.globals.y46A45[0x46a49 - 0x46a45]=next.globals.y46A45[0x46a47 - 0x46a45];
        next.globals.y46A45[0x46a4a - 0x46a45]=next.globals.y46A45[0x46a48 - 0x46a45];
        loop.deferredPitchUpdate();
        ++loop.r[0];loop.r[5]+=6;loop.r[0]+=6;loop.r[1]+=3;
        loop.deferredSecondPitchUpdate();
        loop.r[5]-=6;loop.r[1]-=3;loop.r[0]-=7;
        if(!next.valid)return Status::unavailableSourceAddress;
    }
    const bool saw=next.globals.y46A45[0x46a50 - 0x46a45]==0x54a;
    // P54A additionally transfers the actual pitch coefficient before gating.
    if(saw)next.state.workX[4]=next.state.workY[4];
    next.globals.firstDeferredArmed=true; // P559/P54A arm their own deferred site.
    const auto gate=std::int64_t(next.state.voiceY[14])+next.state.workX[3]+next.globals.y46A45[0x46a53 - 0x46a45];
    Result value;value.frames=visit.frames55FD9;value.silentGate=!coupled&&gate>=-1&&gate<=1;
    if(!value.silentGate) {
        const auto primed=classic_setup::primeBlock(next.state,globals.priorYB1B);
        if(!coupled&&!alternate)next.state.workY[1]=next.state.voiceY[14];
        loop.r={0x67,0xb20,0,0x6a,0xb1c,0x6a,0xc00,0};
        loop.a=primed.accumulatorA;loop.b=primed.accumulatorB;loop.x0=primed.x0;loop.x1=primed.x1;
        loop.y0=visit.frames55FD9;loop.y1=primed.y1;loop.e=primed.extension;loop.init=true;loop.sourceMix=visit.partTargetYD;loop.saw=saw;
        if(coupled||alternate) {
            next.state.workX[5]=next.state.voiceY[10];
            next.state.workY[2]=next.state.voiceY[14];
            const auto seed=classic_setup::primeBlock(next.state,globals.priorYB1B);
            classic_detail::PrimaryCoupledLoop<detail::Memory> both(memory);
            both.r={0x67,0xb20,0,0x6a,0xb1c,0x6a,0xc00,0};
            both.a=seed.accumulatorA;both.b=seed.accumulatorB;both.x0=seed.x0;both.x1=seed.x1;
            both.y0=visit.frames55FD9;both.y1=seed.y1;both.e=seed.extension;
            both.init=true;both.pendingSecond=!cold;both.spectralSecond=next.globals.y46A45[0x46a51 - 0x46a45]==0x584;
            both.saw=saw;both.splitSources=visit.splitSources;both.sourceMix=visit.partTargetYD;both.sync=next.globals.y46A45[0x46a4d - 0x46a45]!=0;both.ring=visit.ringModulation;
            both.modulationAddress=next.globals.y46A45[0x46a4c - 0x46a45];
            both.modulationMode=!next.globals.y46A45[0x46a4b - 0x46a45]?0:visit.couplingMode==0x6bc?4:visit.couplingMode==0x6a0?1:visit.couplingMode==0x6aa?2:both.sync?3:0;
            if(alternate)both.renderAlternate(visit.frames55FD9);
            else both.render(visit.frames55FD9);
            if(!next.valid)return Status::unavailableSourceAddress;
            value.crossings=both.crosses;value.skips=both.skips;next.globals.firstDeferredArmed=both.init;
        } else {
            loop.render(visit.frames55FD9);
            if(!next.valid)return Status::unavailableSourceAddress;
            value.crossings=loop.crosses;value.skips=loop.skips;next.globals.firstDeferredArmed=loop.init;
        }
    }
    if(alternate&&!value.silentGate) {
        using I=std::int64_t;
        // P4B8 branches to the actual P4F7D2 output schedule. Its retained
        // X23 is the previous RAW source word, not the prior shaped output.
        const auto transfer=[](I a){return dsp_lab::runtime::floorShiftClampI64x2<24,24>({a,0})[0];};
        const I reduction=I(0x7fffff)-std::max(next.globals.y46A45[0x46a55 - 0x46a45],next.globals.y46A45[0x46a56 - 0x46a45]);
        const auto negative=transfer((I(*globals.rateX48167)+reduction)*classic_detail::Q);
        const auto positive=transfer(std::max<I>(0,I(*globals.rateX48167)-reduction)*classic_detail::Q);
        Word previous=next.state.voiceX[0x23-0x15];
        for(unsigned i=0;i<visit.frames55FD9;++i) {
            const auto raw=next.output[i];
            I a=I(raw)*classic_detail::Q-2*I(negative)*previous;
            a+=2*I(positive)*raw;
            next.output[i]=transfer(a);previous=raw;
        }
        next.state.voiceX[0x23-0x15]=previous;
    }
    for(unsigned i=0;i<17;++i){physical.x15[i]=next.state.voiceX[i];physical.y15[i]=next.state.voiceY[i];}
    cache.x=next.state.workX;cache.y=next.state.workY;globals=next.globals;
    for(unsigned i=0;i<visit.frames55FD9;++i)output[i]=next.output[i];
    if(visit.splitSources){value.hasSplitOutput=true;value.splitOutput=next.splitOutput;}
    result=value;return Status::applied;
}
} // namespace virion::ti2::primary_word
