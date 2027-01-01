// Opt-in fixture for docs/research/lfo-saw-notification-candidate.patch.
// Requires that unapplied candidate; it is not a default Engine regression.
#define VIRION_PRESET_FEATURE_AUDIT 1
#define VIRION_EFFECTS_TEST_COUNTERS 1
#include <virion/engine.hpp>
#include <virion/ti2_lfo_saw_adapter.hpp>
#include "../../tests/allocation_probe.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {
using namespace virion;
unsigned checks=0;
void check(bool value,const char* message) {
    ++checks;
    if(!value)throw std::runtime_error(message);
}
// Deliberately authored curves: these are not firmware data or a sonic fixture.
ti2::EnvelopeTables envelopes(bool saw) {
    ti2::EnvelopeTables t;
    t.hasSustainSlope=t.hasLfoExponential=true;
    t.hasLfoSawInverse=saw;
    t.attack.fill(16384);t.decay.fill(8192);
    for(unsigned i=0;i<t.sustain.size();++i)
        t.sustain[i]=std::int32_t(std::int64_t(i)*i*0x7fffff/1024);
    t.lfoExponential.fill(128);t.lfoSawInverse.fill(0);
    return t;
}
ti2::OscillatorTables oscillators() {
    ti2::OscillatorTables t;t.hasMix=t.hasClassic=true;
    t.mixProfile={0x600000,0x600000,-0x200000,0x600000,-0x600000,0x200000};
    t.classicSamples={-4194304,0,4194304,0,-4194304,0};
    for(auto& wave:t.classic){wave.center=32;wave.scale=32;}
    for(unsigned i=0;i<t.exponential.size();++i)
        t.exponential[i]=std::int32_t(std::min(8388607.,std::round(std::exp2(double(i)/64.-1)*8388608.)));
    for(unsigned i=0;i<t.density.size();++i)t.density[i]=std::int32_t(std::min(8388607u,i*2097152u));
    for(unsigned i=0;i<t.spread.size();++i)t.spread[i]=std::int32_t(std::min(8388607u,i*262144u));
    return t;
}
Patch patch() {
    Patch p;p.gain=.1;p.oscillatorMix=.25;
    p.oscillator1=Waveform::saw;p.oscillator2=Waveform::pulse;
    p.amplitude={0,0,1,.01};p.amplitudeVelocityAmount=0;
    p.filter1Mode=p.filter2Mode=FilterMode::bypass;
    p.ti2OscillatorMix=true;p.effects.expanded=true;p.tiModulation.enabled=true;
    p.lfos[0].waveform=LfoWave::saw;p.lfos[0].rateHz=40.;
    p.tiModulation.lfos[0].envelope=true;
    p.tiModulation.lfo1Depths[4]=32;
    return p;
}
std::unique_ptr<Engine> engine(Patch p,bool saw,unsigned lanes=1) {
    p.unison=static_cast<UnisonCount>(lanes);
    auto e=std::make_unique<Engine>(48000.);
    check(e->setTI2OscillatorTables(oscillators()),"oscillator fixture admission");
    check(e->setTI2EnvelopeTables(envelopes(saw)),"envelope fixture admission");
    check(e->setSharedUnisonFilter(true)&&e->setPatch(p),"patch admission");
    e->prepare(48000.);e->setTempo(120.);return e;
}
std::vector<Stereo> render(Engine& e,unsigned frames,unsigned block) {
    std::vector<Stereo> out(frames);
    const auto before=allocation_probe::allocations;
    allocation_probe::trackAllocations=true;
    for(unsigned at=0;at<frames;at+=block)
        e.renderVoiceBank(out.data()+at,std::min(block,frames-at));
    allocation_probe::trackAllocations=false;
    check(allocation_probe::allocations==before,"processing allocation");
    for(const auto& x:out)check(std::isfinite(x.left)&&std::isfinite(x.right),"nonfinite audio");
    return out;
}
void equal(const std::vector<Stereo>& a,const std::vector<Stereo>& b,const char* message) {
    check(a.size()==b.size()&&std::memcmp(a.data(),b.data(),a.size()*sizeof(Stereo))==0,message);
}
void clocks(const Engine& a,const Engine& b,unsigned lanes) {
    for(unsigned lane=0;lane<lanes;++lane)
        for(unsigned lfo=0;lfo<3;++lfo)
            check(a.presetLaneLfoPhaseForAudit(0,lane,lfo)==b.presetLaneLfoPhaseForAudit(0,lane,lfo),"phase/cadence changed");
}
void notification(const Engine& e,bool exact) {
    const auto value=e.presetLaneLfoValuesForAudit(0,0)[0];
    const auto actual=e.presetPrimaryLfoNotifiedForAudit();
    if(!exact) {
        check(actual[0]==value&&actual[1]==(1.+value)*.5,"Saw notification fallback must not retain a word");
        return;
    }
    const auto word=std::int32_t(std::llround(value*8388608.));
    check(word>=0&&word<=8388607,"fixed Saw must retain unipolar B/Q23");
    const auto main=std::uint32_t(word)&0xfffe00u;
    const auto alias=std::uint32_t(std::min<std::int64_t>(8388607,std::int64_t(word)+4194304))&0xfffe00u;
    check(actual[0]==double(main)/4194304.&&actual[1]==double(alias)/8388608.,
          "Engine must publish original masked Saw main and alias units");
}
}

int main() {try {
    // At neutral contour the recovered law has a closed-form integer ramp.
    // Observe the phase before service; do not infer a service-to-host ratio.
    auto p=patch();auto exact=engine(p,true),legacy=engine(p,false);
    exact->noteOn(60,100);legacy->noteOn(60,100);
    unsigned services=0;
    for(unsigned frame=0;frame<512;++frame) {
        const double phase=exact->presetLaneLfoPhaseForAudit(0,0,0);
        (void)render(*exact,1,1);(void)render(*legacy,1,1);
        clocks(*exact,*legacy,1);
        notification(*exact,true);notification(*legacy,false);
        if(exact->presetLaneLfoPhaseForAudit(0,0,0)!=phase) {
            const auto coordinate=std::clamp(std::int32_t(std::floor(phase*16777216.))-0x800000,-0x800000,0x7fffff);
            const auto expected=std::min(8388607,(8388608-coordinate)/2);
            check(exact->presetLaneLfoValuesForAudit(0,0)[0]==expected/8388608.,"Engine must use original integer Saw value");
            ++services;
        }
    }
    check(services>1,"Saw positive must execute");
    // Merely adding the optional resource must not change unrelated paths.
    for(unsigned profile=0;profile<9;++profile) {
        p=patch();
        if(profile==0)p.ti2OscillatorMix=false;
        if(profile==1)p.tiModulation.lfos[0].envelope=false;
        if(profile==2)p.tiModulation.lfos[0].trigger=2;
        if(profile==3)p.lfos[0].waveform=LfoWave::sine;
        if(profile==4){p.tiModulation.lfo1Depths[4]=0;p.tiModulation.lfo2Depths[0]=32;p.lfos[1]=p.lfos[0];p.tiModulation.lfos[1]=p.tiModulation.lfos[0];}
        if(profile==5)p.tiModulation.slots[0].destinations[0]=44;
        if(profile==6){p.tiModulation.slots[0].source=24;p.tiModulation.slots[0].destinations[0]=44;p.tiModulation.slots[0].amounts[0]=16;}
        if(profile==7)p.tiModulation.lfos[0].destination=44;
        if(profile==8)p.tiModulation.softDestinations[0]=48;
        auto a=engine(p,false),b=engine(p,true);a->noteOn(60,100);b->noteOn(60,100);
        equal(render(*a,2048,37),render(*b,2048,37),"ineligible path changed with optional resource");
        clocks(*a,*b,1);
        notification(*a,false);notification(*b,false);
    }
    // Fade is still the native post-value policy. Its unproven original word
    // publication must use the complete legacy notification carrier.
    {p=patch();p.tiModulation.lfos[0].fade=1;auto a=engine(p,true);a->noteOn(60,100);
     (void)render(*a,257,37);notification(*a,false);}
    // Scope/resource transitions must not leave a previously published word.
    {p=patch();auto a=engine(p,true);a->noteOn(60,100);(void)render(*a,257,37);notification(*a,true);
     const auto before=a->presetPrimaryLfoNotifiedForAudit();
     check(!a->setTI2EnvelopeTables(envelopes(false)),"active resource replacement must reject");
     check(a->presetPrimaryLfoNotifiedForAudit()==before,"busy resource rejection preserves owner");
     a->panic();notification(*a,false);
     check(a->setTI2EnvelopeTables(envelopes(false)),"commit old resource while idle");a->noteOn(60,100);
     (void)render(*a,257,37);notification(*a,false);
     a->panic();check(a->setTI2EnvelopeTables(envelopes(true)),"restore Saw resource while idle");
     a->noteOn(60,100);(void)render(*a,257,37);notification(*a,true);
     p.tiModulation.slots[0].destinations[0]=44;check(a->setPatch(p),"select dormant writer");notification(*a,false);
     (void)render(*a,257,37);notification(*a,false);
     p.tiModulation.slots[0].destinations[0]=0;check(a->setPatch(p),"clear writer");(void)render(*a,257,37);notification(*a,true);
     p.tiModulation.lfo1Depths[4]=0;check(a->setPatch(p),"remove source demand");(void)render(*a,257,37);notification(*a,false);
     a->panic();notification(*a,false);}
    // Completed envelopes publish zero, rather than the last nonzero B word.
    {p=patch();auto a=engine(p,true);a->noteOn(60,100);unsigned frames=0;
     do {(void)render(*a,127,37);frames+=127;}while(a->presetLaneLfoValuesForAudit(0,0)[0]!=0.&&frames<200000);
     check(frames<200000,"Saw completion must be exercised");
     notification(*a,true);const auto phase=a->presetLaneLfoPhaseForAudit(0,0,0);
     (void)render(*a,2048,37);notification(*a,true);
     check(a->presetLaneLfoValuesForAudit(0,0)[0]==0.&&a->presetLaneLfoPhaseForAudit(0,0,0)==phase,"completed Saw stays stopped");}
    for(unsigned lanes:{1u,4u}) {
        p=patch();p.unison=static_cast<UnisonCount>(lanes);
        auto a=engine(p,true,lanes),b=engine(p,true,lanes);
        a->noteOn(60,100);b->noteOn(60,100);
        equal(render(*a,2048,2048),render(*b,2048,37),"Saw callback partition");clocks(*a,*b,lanes);
        for(int contour:{-60,0,63}) {
            p.tiModulation.lfos[0].contour=std::int8_t(contour);
            check(a->setPatch(p)&&b->setPatch(p),"held contour edit");
            equal(render(*a,257,257),render(*b,257,37),"held contour partition");clocks(*a,*b,lanes);
        }
        auto invalid=envelopes(true);invalid.hasLfoExponential=false;
        const auto notified=a->presetPrimaryLfoNotifiedForAudit();
        check(!a->setTI2EnvelopeTables(invalid),"reject incomplete Saw resource");
        check(a->presetPrimaryLfoNotifiedForAudit()==notified,"resource rejection must preserve notification ownership");
        equal(render(*a,257,37),render(*b,257,37),"resource rejection must preserve live state");
        a->panic();a->prepare(48000.);check(a->setPatch(p),"reset patch");
        check(!a->setTI2EnvelopeTables(invalid),"idle malformed resource rejection");
        auto fresh=engine(p,true,lanes);a->noteOn(60,100);fresh->noteOn(60,100);
        equal(render(*a,2048,37),render(*fresh,2048,37),"Saw reset/reuse");
    }
    std::cout<<"PASS Saw Engine original-value integration, optional-resource nulls, phase, partitions, held edits, atomic resource rejection, reset, finite and allocation checks="<<checks<<'\n';
    return 0;
}catch(const std::exception& e){allocation_probe::trackAllocations=false;std::cerr<<e.what()<<'\n';return 1;}}
