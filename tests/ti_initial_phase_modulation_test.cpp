#define VIRION_EFFECTS_TEST_COUNTERS
#define VIRION_PRESET_FEATURE_AUDIT
#include "virion/engine.hpp"
#include "virion/virus_performance.hpp"
#include <cstdlib>
#include <iostream>
namespace {
void check(bool ok,const char* why){if(!ok){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}}
std::vector<float> render(virion::Patch patch,bool edit=false,unsigned block=32) {
    auto engine=std::make_unique<virion::Engine>();engine->prepare(48000);
    check(engine->setPatch(patch),"phase fixture accepted");engine->prepare(48000);
    engine->noteOn(65,64);std::vector<float> out(4096),right(4096);
    for(unsigned i=0;i<out.size();) {
        if(i==2048 && edit){patch.tiModulation.slots[0].amounts[0]=63;check(engine->setPatch(patch),"held phase route edit accepted");}
        const auto count=std::min({block,unsigned(out.size())-i,2048u-(i%2048)});
        engine->render(out.data()+i,right.data()+i,count);i+=count;
    }
    return out;
}
}
int main() {
    using namespace virion;
    check(hasTIMatrixDestination(88)&&std::string(virus_performance_detail::matrixDestinations[88])=="Osc Initial Phase","phase receiver has a named destination");
    for(unsigned raw=0;raw<128;++raw)for(unsigned source=0;source<3;++source)
        check(ti2::wavetableInitialPhaseWord(int32_t(raw)*65536,source)==ti2::wavetableInitialPhase(raw,source),
              "fractional carrier entry preserves every static initial-phase endpoint");
    Patch patch;patch.oscillator1=patch.oscillator2=Waveform::saw;
    patch.oscillatorMix=.5;patch.detuneCents=0;patch.gain=.01;patch.amplitude={0,0,1,0};
    patch.tiModulation.enabled=true;patch.ti2PitchControls=true;patch.ti2OscInitPhase=64;
    const auto baseline=render(patch);
    patch.tiModulation.slots[0]={33,{{88,0,0}},{{0,0,0}}};
    check(render(patch)==baseline,"neutral phase route is byte-identical to no assignment");
    check(render(patch,true)==baseline,"editing the phase assignment leaves a held note unchanged");
    patch.tiModulation.slots[0].amounts[0]=63;
    check(render(patch)!=baseline,"phase assignment affects a new note");
    check(render(patch)==render(patch,false,37),"phase assignment is callback independent");
    auto engine=std::make_unique<Engine>();engine->prepare(48000);check(engine->setPatch(patch),"latch fixture loads");engine->prepare(48000);
    engine->noteOn(65,64);float left[32]{},right[32]{};engine->render(left,right,32);
    const auto latched=engine->presetInitialPhaseWordForAudit();
    check(latched>64*65536,"positive route reaches note-on phase carrier");
    patch.tiModulation.slots[0].amounts[0]=-64;check(engine->setPatch(patch),"opposite amount loads");engine->render(left,right,32);
    check(engine->presetInitialPhaseWordForAudit()==latched,"per-note carrier persists through held route edits");
    engine->panic();patch.tiModulation.slots[0]={24,{{88,0,0}},{{31,0,0}}};
    check(engine->setPatch(patch),"polyphonic velocity-to-phase route accepted");
    engine->noteOn(60,32);engine->render(left,right,32);
    const auto first=engine->presetInitialPhaseWordForAudit(0);
    engine->noteOn(67,100);engine->render(left,right,32);
    check(engine->presetInitialPhaseWordForAudit(0)==first,"second note does not replace first note's phase latch");
    check(engine->presetInitialPhaseWordForAudit(1)>first,"simultaneous notes retain independent velocity-driven phase latches");
    std::cout<<"PASS: initial phase receiver, static compatibility, note-on latch and callback partition\n";
}
