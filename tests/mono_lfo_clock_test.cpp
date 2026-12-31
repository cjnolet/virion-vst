#define VIRION_EFFECTS_TEST_COUNTERS 1
#define VIRION_PRESET_FEATURE_AUDIT 1
#include "virion/engine.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>
static double phase(unsigned index, bool mono, unsigned keyFollow, bool envelope, unsigned trigger,
                    bool tempoSync=false) {
 virion::Engine engine(48000.); virion::Patch patch;
 patch.tiModulation.enabled=true;
 patch.lfos[index].rateHz=3.;
 patch.lfos[index].tempoSync=tempoSync;
 patch.lfos[index].beatsPerCycle=2.;
 auto& lfo=patch.tiModulation.lfos[index];lfo.mono=mono;lfo.envelope=envelope;lfo.trigger=trigger;lfo.keyFollow=keyFollow;lfo.destination=3;lfo.amount=16;
 engine.setPatch(patch);engine.noteOn(48,100);
 std::vector<float> left(1024),right(1024);engine.render(left.data(),right.data(),left.size());
 return engine.presetLaneLfoPhaseForAudit(0,0,index);
}
int main(){
 for(unsigned index:{0u,1u}){
 for(unsigned trigger:{0u,1u}){
  const auto base=phase(index,true,0,false,trigger),follow=phase(index,true,52,false,trigger);
  if(base!=follow){std::cerr<<"FAIL mono retained keyfollow changes clock\n";return 1;}
 }
 if(phase(index,false,0,false,1)==phase(index,false,52,false,1)){std::cerr<<"FAIL poly keyfollow lost\n";return 1;}
 for (bool mono : {false, true}) {
  if (phase(index, mono, 0, true, 1) != phase(index, mono, 52, true, 1)) {
   std::cerr << "FAIL free envelope Key Follow changed phase\n";
   return 1;
  }
 }
 for (bool envelope : {false, true}) {
  if (phase(index, false, 0, envelope, 1, true) != phase(index, false, 127, envelope, 1, true)) {
   std::cerr << "FAIL clocked poly Key Follow changed phase\n";
   return 1;
  }
 }
 }
 std::cout<<"PASS TI clocked, free mono and free envelope clocks ignore Key Follow; free poly retains it\n";
}
