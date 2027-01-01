#define VIRION_PRESET_FEATURE_AUDIT 1
#define VIRION_EFFECTS_TEST_COUNTERS 1
#include <virion/engine.hpp>
#include <iostream>
#include <memory>
#include <stdexcept>
namespace {
void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
virion::ti2::OscillatorTables oscillators(){
 virion::ti2::OscillatorTables t;t.hasMix=t.hasClassic=true;
 t.mixProfile={0x600000,0x600000,-0x200000,0x600000,-0x600000,0x200000};
 t.classicSamples={-4194304,0,4194304,0,-4194304,0};
 for(auto& w:t.classic){w.center=32;w.scale=32;}
 for(unsigned i=0;i<t.exponential.size();++i)t.exponential[i]=int32_t(std::min(8388607.,std::round(std::exp2(double(i)/64-1)*8388608.)));
 for(unsigned i=0;i<t.density.size();++i)t.density[i]=int32_t(std::min(8388607u,i*2097152u));
 for(unsigned i=0;i<t.spread.size();++i)t.spread[i]=int32_t(std::min(8388607u,i*262144u));return t;
}
virion::ti2::WaveLibrary waves(){
 virion::ti2::WaveLibrary w;w.indexSharpness.fill(32768);auto& t=w.waves[0];
 t.frames=2;t.stride=4;t.bands.push_back({8388607,2,2,false});
 t.samples={0,100,-100,0,0,-100,100,0,0,0};return w;
}
}
int main(){try{
 // Procedurally authored fixture only: no firmware, files or private arrays.
 auto e=std::make_unique<virion::Engine>(48000.);auto o=oscillators();auto w=waves();
 virion::ti2::EnvelopeTables env;env.hasSustainSlope=true;env.attack.fill(16384);env.decay.fill(8192);
 env.hasLfoExponential=true;env.lfoExponential.fill(128);
 check(e->setTI2OscillatorTables(o)&&e->setTI2Waves(w)&&e->setTI2EnvelopeTables(env),"authored resource admission");
 unsigned cases=0;
 for(unsigned lane=0;lane<2;++lane)for(unsigned route=0;route<3;++route)for(int amount=0;amount<128;++amount){
  virion::Patch p;p.oscillator1=virion::Waveform::wavetable;p.wavetableIds[0]=0;
  p.ti2OscillatorMix=p.ti2WavePhase=p.tiModulation.enabled=true;
  p.lfos[lane].waveform=virion::LfoWave::triangle;p.tiModulation.lfos[lane].envelope=true;
  if(route==2){p.tiModulation.lfos[lane].destination=73;p.tiModulation.lfos[lane].amount=std::int8_t(amount-64);}
  else {auto& s=p.tiModulation.slots[0];s.source=std::uint8_t((route?29:21)+lane);s.destinations[0]=73;s.amounts[0]=std::int8_t(amount-64);}
  check(e->setPatch(p),"authored wavetable patch admission");
  for(int word:{0,1,511,512,4194304,8388096,8388607}){
   std::array<double,3> carrier{};carrier[lane]=double(word)/4194304.;
   const int source=int(dsp_lab::sign_extend(std::uint32_t(route==1?std::min(8388607,word+4194304):word)&0xfffe00u,24));
   const int depth=virion::ti2::matrixDepthWord(amount-64);
   // Original Q16 publication advances 128 raw index steps. The native
   // normalized wavetable coordinate spans 127 raw index steps.
   const double expected=double(std::int64_t(source)*depth)/70368744177664.*(128./127.);
   const auto actual=e->presetTIMatrixForAudit(carrier);
   check(std::abs(actual[73]-expected)<1e-15,"Triangle envelope wavetable index receiver must use 128/127 raw-step units");
   check(actual[6]==0.,"independent wavetable position destination must remain untouched");++cases;
  }
 }
 check(cases==5376,"declared actual Engine audit cases");
 std::cout<<"PASS5376 authored resource-free Engine wavetable-index receiver cases\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
