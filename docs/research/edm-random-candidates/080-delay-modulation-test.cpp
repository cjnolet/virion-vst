#include "virion/effects.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
#include "captured_delay_vectors.inc"
using namespace virion;
using namespace virion::ti2;
static unsigned checks=0;
static void check(bool value) { ++checks; if(!value) throw std::runtime_error("delay080 assertion "+std::to_string(checks)); }
struct Provider {
    ClassicDelayFreshNotesServiceModel service;
    unsigned calls=0, admitted=0;
    static bool get(void* owner,std::uint32_t phase,unsigned /*waveform*/,std::array<std::int32_t,2>& out) {
        auto& p=*static_cast<Provider*>(owner);++p.calls;
        if(!p.service.ready())return false;
        // EXPLICIT supplied captured coordinates; NO oscillator model or
        // waveform-identity assertion, and no full-render fidelity claim.
        check(phase==(((p.admitted+1u)*3916u)&0xffffffu));
        out={1476332,6912276};++p.admitted;return true;
    }
};
static void operatorChecks() {
    ClassicDelayModulationState state;
    for (const auto& c : captured) {
        state.reset();check(state.restore(c.phaseBefore,c.histories));
        ClassicDelayAdmittedVector input;input.rateWord=7832;input.lanes=c.operands;
        check(state.beginVector(input));check(state.phase()==c.phaseAfter);
        check(!state.beginVector(input)); // partial-vector replacement rejected
        for(unsigned lane=0;lane<2;++lane){check(state.targets()[lane]==c.targets[lane]);check(state.steps()[lane]==c.steps[lane]);}
        for(unsigned frame=0;frame<64;++frame){std::array<std::int64_t,2> b{};check(state.next(b));for(unsigned lane=0;lane<2;++lane)check(b[lane]==c.reads[lane][frame]);}
        check(state.histories()==c.persisted);std::array<std::int64_t,2> untouched{17,19};check(!state.next(untouched));check(untouched==std::array<std::int64_t,2>{17,19});
    }
    // Adjacent captured vectors really carry the separate fractional histories.
    check(captured[0].persisted==captured[1].histories);check(captured[2].persisted==captured[3].histories);
    state.reset();ClassicDelayAdmittedVector input;input.rateWord=7832;input.lanes=captured[0].operands;input.initializeHistory=true;
    for(unsigned i=0;i<4;++i){check(state.beginVector(input));check(state.phase()==(i+1)*3916);for(unsigned k=0;k<64;++k){std::array<std::int64_t,2>b{};check(state.next(b));}}
    state.reset();input.rateWord=8261;check(state.beginVector(input));check(state.phase()==4130);
    // Zero-source tails are not inspected by the core and cannot pause phase.
    state.reset();input.rateWord=7832;
    for(unsigned i=0;i<1805;++i){check(state.beginVector(input));for(unsigned k=0;k<64;++k){std::array<std::int64_t,2>b{};check(state.next(b));}}
    check(state.phase()==((1805u*3916u)&0xffffffu));
    std::vector<std::int64_t> reference;
    for(const unsigned block:{1u,63u,64u,65u,256u}){
        state.reset();std::vector<std::int64_t> actual;
        for(unsigned offset=0;offset<4096;offset+=block)for(unsigned j=0;j<std::min(block,4096-offset);++j){if(!state.pending()){input.initializeHistory=offset==0&&j==0;check(state.beginVector(input));}std::array<std::int64_t,2>b{};check(state.next(b));actual.insert(actual.end(),b.begin(),b.end());}
        if(reference.empty())reference=actual;else check(actual==reference);
    }
    Provider provider;check(!provider.service.ready());provider.service.publishRenderedNoteWork();check(provider.service.ready());for(unsigned i=0;i<1805;++i)check(provider.service.ready());provider.service.reset();check(!provider.service.ready());
}
static void nativeChecks(const EnvelopeTables& tables) {
    for(unsigned raw=0;raw<128;++raw){const auto word=classicFreeRateWord(tables.decay,raw,48000.);check(classicChorusRateHz(tables.decay,raw,48000.)==double(word/2)*48000./(64.*16777216.));}
    check(classicFreeRateWord(tables.decay,40,48000.)==7832);check(classicFreeRateWord(tables.decay,41,48000.)==8261);
    unsigned changed=0;
    for(unsigned kind=0;kind<9;++kind){
        Effects base, candidate;base.prepare(48000.);candidate.prepare(48000.);Provider provider;
        for(auto* fx:{&base,&candidate})fx->setTI2ClassicChorusRateCurve(tables.decay);
        candidate.setTI2ClassicDelayVectorSource(&Provider::get,&provider);
        EffectsSettings s;s.distortionMix=s.chorusMix=s.reverbMix=0.;s.delayEnabled=true;s.delayType=0;s.delayMode=1;s.delaySync=false;s.delaySeconds=.375;s.delayMix=.7;s.delayFeedback=.2;s.delayModRateHz=.01*std::pow(2000.,40./127.);s.delayModDepthMs=50.*6./127.;s.delayWaveform=1;
        if(kind==1)s.delayModDepthMs=0.;if(kind==2)s.delayMix=0.;if(kind==4)s.delayMode=2;if(kind==5)s.delayType=1;if(kind==6)s.expanded=true;
        if(kind==7)for(auto* fx:{&base,&candidate})fx->setTI2ResearchModels(true);
        if(kind==8)for(auto* fx:{&base,&candidate})fx->setTILegacyModules(Effects::tiLegacyModuleForMatrixDestination(70));
        const bool imported=kind!=3;for(auto* fx:{&base,&candidate})fx->setSettings(s,120.,true,imported);
        bool different=false;
        for(unsigned frame=0;frame<48000;++frame){
            if(frame==1000)provider.service.publishRenderedNoteWork();
            if(frame==10000)candidate.setSettings(s,120.,false,imported);
            const double v=frame>=1000&&frame<20000?.05*std::sin(frame*.13):0.;const Stereo signal{v,v*.4};
            const auto a=base.process(signal),b=candidate.process(signal);check(std::isfinite(b.left)&&std::isfinite(b.right));
            different|=a.left!=b.left||a.right!=b.right;
            if(frame==900)check(provider.admitted==0);
        }
        if(kind==0){check(different);check(provider.admitted>700);++changed;}else check(!different);
        if(kind>=2)check(provider.calls==0);
    }
    std::cout<<"native_positive_changed "<<changed<<" unaffected_cases 8\n";
}
int main(int argc,char**argv){try{check(argc==2);EnvelopeTables tables;std::ifstream stream(argv[1]);check(loadEnvelopeTables(stream,tables));operatorChecks();nativeChecks(tables);std::cout<<"checks "<<checks<<" captured_read_words 512 captured_persisted_words 8\n";}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
