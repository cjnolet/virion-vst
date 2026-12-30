#define VIRION_EFFECTS_TEST_COUNTERS 1
#define VIRION_PRESET_FEATURE_AUDIT 1
#include "virion/engine.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>
static double phase(unsigned index, bool mono, unsigned keyFollow, bool envelope, unsigned trigger) {
 virion::Engine engine(48000.); virion::Patch patch;
 patch.tiModulation.enabled=true;
 patch.lfos[index].rateHz=3.;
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
 if(phase(index,true,0,true,1)==phase(index,true,52,true,1)){std::cerr<<"FAIL envelope guard changed\n";return 1;}
 }
 std::cout<<"PASS mono clock ignores retained Key Follow; poly/envelope paths preserved\n";
}
