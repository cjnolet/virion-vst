#include "virion/effects.hpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <vector>
using namespace virion;
namespace {
void check(bool ok,const char* text){if(!ok){std::cerr<<text<<'\n';std::exit(1);}}
bool exact(const std::vector<Stereo>&a,const std::vector<Stereo>&b){return a.size()==b.size()&&std::memcmp(a.data(),b.data(),a.size()*sizeof(Stereo))==0;}
std::vector<Stereo> render(unsigned kind,unsigned type,unsigned wave,bool recovered,unsigned modules,double feedback,double delay,double rate){
 Effects fx;fx.prepare(rate);fx.setTI2ResearchModels(kind==2);fx.setTILegacyModules(modules);
 if(recovered){std::array<std::int32_t,37> curve{};curve.fill(8000000);fx.setTI2ClassicChorusRateCurve(curve);}
 EffectsSettings s;s.expanded=kind==3;s.chorusType=type;s.chorusWaveform=wave;s.chorusMix=.6;s.chorusRateHz=.7;s.chorusDepthMs=2;s.chorusFeedback=feedback;s.chorusDelayMs=delay;s.delayMix=s.reverbMix=s.distortionMix=0;
 fx.setSettings(s,120,true,kind!=1);fx.reset();std::vector<Stereo> out(8192);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<out.size();++i){
  if(i==2048){s.chorusMix=0;fx.setSettings(s,120,true,kind!=1);}
  if(i==2560){s.chorusMix=.6;fx.setSettings(s,120,true,kind!=1);}
  if(i==4096)fx.reset();
  if(i==5120){s.chorusDepthMs=3;fx.setSettings(s,120,false,kind!=1);}
  const double input=i<6144?.13*std::sin(2*pi*347*i/rate)+.07*std::sin(2*pi*1879*i/rate):0;
  out[i]=fx.process({input,.7*input});check(std::isfinite(out[i].left)&&std::isfinite(out[i].right),"nonfinite");
 }
 allocation_probe::trackAllocations=false;check(allocation_probe::allocations==0,"real-time allocation");return out;
}
}
int main(int argc,char**argv){
 const bool observe=argc>1&&std::string(argv[1])=="--observe";std::ofstream dump;if(argc>2)dump.open(argv[2],std::ios::binary);
 unsigned cases=0;
 for(double rate:{44100.,48000.,96000.})for(unsigned kind=0;kind<4;++kind)for(unsigned type:{0u,1u,2u,4u})for(unsigned wave:{0u,1u,2u,5u})for(bool recovered:{false,true})for(unsigned modules:{0u,8u}){
  const auto base=render(kind,type,wave,recovered,modules,.35,7,rate),feedback=render(kind,type,wave,recovered,modules,0,7,rate),delay=render(kind,type,wave,recovered,modules,.35,11,rate);
  if(!observe&&kind==0&&type==1&&wave==1){
   check(!exact(base,feedback),"imported Classic1 feedback ignored");check(!exact(base,delay),"imported Classic1 delay ignored");
   const auto assigned=render(kind,type,wave,recovered,8,.35,7,rate);check(exact(base,assigned),"static/assigned consumer mismatch");
  }
  if(dump.is_open()){for(const auto* data:{&base,&feedback,&delay})dump.write(reinterpret_cast<const char*>(data->data()),std::streamsize(data->size()*sizeof(Stereo)));check(bool(dump),"dump failed");}
  ++cases;
 }
 // Fresh zero input and reset must stay exactly silent at each supported rate.
 for(double rate:{44100.,48000.,96000.}){Effects fx;fx.prepare(rate);EffectsSettings s;s.chorusType=1;s.chorusWaveform=1;s.chorusMix=.7;s.chorusFeedback=.8;fx.setSettings(s,120,true,true);for(unsigned pass=0;pass<2;++pass){fx.reset();for(unsigned i=0;i<8192;++i){auto y=fx.process({});check(y.left==0&&y.right==0,"reset silence");}}}
 std::cout<<"PASS "<<cases<<" profiles/rates/selectors/waveforms/resources/module masks, feedback/delay controls, held/reset/reactivation/tails/silence/allocation\n";
}
