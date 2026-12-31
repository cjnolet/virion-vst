#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>
namespace {
using namespace virion;
void check(bool ok,const char* label){if(!ok){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}}
ti2::EnvelopeTables envelopes(){
 ti2::EnvelopeTables t;t.hasSustainSlope=true;t.attack.fill(16384);t.decay.fill(8192);
 for(unsigned i=0;i<33;++i)t.sustain[i]=int32_t(int64_t(i)*i*0x7fffff/1024);
 return t;
}
ti2::OscillatorTables oscillators(){
 ti2::OscillatorTables t;t.hasMix=t.hasClassic=true;
 t.mixProfile={0x600000,0x600000,-0x200000,0x600000,-0x600000,0x200000};
 t.classicSamples={-4194304,0,4194304,0,-4194304,0};
 for(auto& w:t.classic){w.center=32;w.scale=32;}
 for(unsigned i=0;i<65;++i)t.exponential[i]=int32_t(std::min(8388607.0,std::round(std::exp2(double(i)/64-1)*8388608.0)));
 for(unsigned i=0;i<5;++i)t.density[i]=int32_t(std::min(8388607u,i*2097152u));
 for(unsigned i=0;i<33;++i)t.spread[i]=int32_t(std::min(8388607u,i*262144u));
 return t;
}
ti2::FilterTables filters(){
 ti2::FilterTables t;
 for(auto& gain:t.gain)gain.fill(0x600000);
 for(unsigned i=0;i<128;++i)t.frequency[i]=int32_t(i)*32768;
 return t;
}
ti2::WaveLibrary waves(){
 ti2::WaveLibrary t;t.indexSharpness.fill(32768);
 auto& w=t.waves[1];w.frames=2;w.stride=5;w.bands.push_back({0x7fffff,2,2,false});
 w.samples={-4194304,0,4194304,0,-4194304,4194304,0,-4194304,0,4194304};return t;
}
Patch patch(unsigned source=0){
 Patch p;p.oscillator1=p.oscillator2=Waveform::sine;
 p.filter1Mode=p.filter2Mode=FilterMode::bypass;p.amplitude={0,0,1,.01};
 p.tiModulation.enabled=p.ti2OscillatorMix=true;p.oscillatorSectionGain=0;
 p.amplitudeVelocityAmount=0;p.gain=.005;p.oscillatorMix=0;
 if(source){p.oscillator12Level=0;if(source==1)p.subLevel=.4;
  if(source==2)p.noiseLevel=.3;if(source==3)p.oscillator3Level=.4;}
 return p;
}
void route(Patch& p,int amount=8,unsigned source=24){p.tiModulation.slots[0].source=uint8_t(source);
 p.tiModulation.slots[0].destinations[0]=22;p.tiModulation.slots[0].amounts[0]=int8_t(amount);}
std::unique_ptr<Engine> engine(Patch p,unsigned profile=0,unsigned rate=48000){
 auto e=std::make_unique<Engine>();
 if(profile!=3&&profile!=7)check(e->setTI2EnvelopeTables(envelopes()),"envelope resource binds");
 if(profile!=4&&profile!=7)check(e->setTI2OscillatorTables(oscillators()),"source resource binds");
 check(e->setTI2Waves(waves()),"synthetic wavetable resource binds");
 if(profile==1)p.effects.expanded=true;
 if(profile==2)check(e->setTI2EffectResearchModels(true),"research profile selects");
 if(profile==5)check(e->setTI2SectionGain(true),"section research override selects");
 if(profile==6){p.tiModulation.enabled=false;p.tiModulation.slots={};}
 check(e->setPatch(p),"patch binds");e->prepare(rate);return e;
}
void renderInto(Engine& e,std::vector<float>& out,unsigned block,bool note=true){
 constexpr unsigned count=4096;std::vector<float> left(count),right(count);
 if(note)e.noteOn(60,127);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned at=0;at<count;at+=block)e.render(left.data()+at,right.data()+at,std::min(block,count-at));
 allocation_probe::trackAllocations=false;check(allocation_probe::allocations==0,"render is allocation-free");
 out=std::move(left);out.insert(out.end(),right.begin(),right.end());
 for(float x:out)check(std::isfinite(x)&&std::abs(x)<1,"finite unrailed output");
}
std::vector<float> render(Patch p,unsigned block=256,unsigned profile=0,unsigned mode=0,unsigned rate=48000){
 auto e=engine(p,profile,rate);
 check(e->setSharedUnisonFilter(mode==2),"shared filter selects");
 check(e->setPairedFilterProcessing(mode==1||mode==4),"paired filter selects");
 if((mode==1||mode==4)&&Engine::supportsNeonVoiceBatching())check(e->setNeonVoiceBatching(true),"cross-note batch selects");
 if(mode){check(e->setTI2FilterTables(filters()),"filter resource binds");p=e->patch();p.filter1Mode=p.filter2Mode=FilterMode::lowpass12;p.ti2ClassicFilters=true;p.unison=mode==4?UnisonCount::one:UnisonCount::four;if(mode==3)p.filterRouting=FilterRouting::split;check(e->setPatch(p),"filter path binds");e->prepare(rate);}
 if(mode==4)e->noteOn(48,127);
 std::vector<float> out;renderInto(*e,out,block);return out;
}
[[maybe_unused]] double energy(const std::vector<float>& a){double sum=0;for(float x:a)sum+=double(x)*x;return sum;}
[[maybe_unused]] void compatibility(unsigned profile,unsigned rate){
 auto p=patch();p.oscillatorSectionGain=.5;p.filterEnvelope={.01,.1,.4,.05};
 if(profile!=0)route(p,-8);
 auto e=engine(p,profile,rate);e->noteOn(60,127);
 std::vector<float> result;
 for(unsigned stage=0;stage<4;++stage){
  if(stage==1){auto q=e->patch();q.oscillatorSectionGain=.75;check(e->setPatch(q),"held raw base edit binds");}
  if(stage==2)e->panic();
  if(stage==3)e->noteOn(60,127);
  std::vector<float> out;renderInto(*e,out,37,false);result.insert(result.end(),out.begin(),out.end());
 }
 std::cout.write(reinterpret_cast<const char*>(result.data()),std::streamsize(result.size()*sizeof(float)));
}
}
#ifndef VIRION_OSC_VOLUME_FIXTURE_ONLY
int main(int argc,char**argv){
 if(argc==4&&std::string(argv[1])=="--compat"){compatibility(unsigned(std::atoi(argv[2])),unsigned(std::atoi(argv[3])));return 0;}
 for(unsigned profile:{0u,1u})for(unsigned source=0;source<4;++source)for(unsigned mode=0;mode<5;++mode){
  auto p=patch(source),q=p;route(p);q.oscillatorSectionGain=.25;
  const auto a=render(p,256,profile,mode),b=render(q,256,profile,mode);
  check(a==b,profile==1?"Expanded FX preserves the independent static A36 target":"positive route matches independent static raw16 control for every source/filter path");
  check(a==render(p,37,profile,mode),"route output preserves callback partition");
  if(source!=2)check(energy(a)>0,"main/sub/OSC3 opens at static raw0");
  else check(a==render(patch(source),256,profile,mode),"noise stays independent of oscillator volume");
 }
 auto p=patch(),q=p;route(p,-8);p.oscillatorSectionGain=.5;q.oscillatorSectionGain=.25;
 check(render(p)==render(q),"negative route enters raw curve and does not attenuate mainVoice again");
 p=patch();route(p,4);p.tiModulation.slots[0].destinations[1]=22;p.tiModulation.slots[0].amounts[1]=4;
 check(render(p)==render(q),"two target legs sum before the curve");
 p=patch();route(p,4);p.tiModulation.slots[1].source=24;p.tiModulation.slots[1].destinations[0]=82;p.tiModulation.slots[1].amounts[0]=4;
 check(render(p)==render(q),"depth modulation reaches section consumer with existing native producer units");
 p=patch();route(p);const auto audible=render(p);
 for(unsigned intervention=0;intervention<3;++intervention){auto off=p;
  if(intervention==0)off.tiModulation.slots[0].source=0;
  if(intervention==1)off.tiModulation.slots[0].destinations[0]=0;
  if(intervention==2)off.tiModulation.slots[0].amounts[0]=0;
  check(energy(render(off))==0,"source/destination/depth knockout stays silent");}
 check(energy(audible)>0,"volume route positive control is audible");
 for(unsigned profile:{0u,1u})for(auto wave:{Waveform::classic,Waveform::saw,Waveform::pulse,Waveform::wavetable})for(unsigned mode=0;mode<5;++mode){
  p=patch();p.oscillator1=p.oscillator2=wave;
  if(wave==Waveform::wavetable){p.wavetableIds={1,1,0};p.ti2WavePhase=true;}
  q=p;route(p);q.oscillatorSectionGain=.25;
  check(render(p,256,profile,mode)==render(q,256,profile,mode),"Classic/endpoint/wavetable model uses the same effective raw section control in either FX profile");
 }
 p=patch();route(p,32);p.oscillatorSectionGain=.5;q=patch();q.oscillatorSectionGain=1;
 check(render(p)==render(q),"positive route clamps at existing curve plateau");
 p=patch();route(p,-8);p.oscillatorSectionGain=.125;
 check(energy(render(p))==0,"negative route clamps before section curve");
 for(int amount:{-12,12}){
  p=patch();p.oscillatorSectionGain=.5;q=p;route(p,amount,28);
  q.oscillatorSectionGain=double(32-amount)/64;
  check(render(p)==render(q),"idle Arp Input subtracts one A36 step per signed depth unit");

  p=patch();p.oscillatorSectionGain=.5;p.lfos[1].waveform=LfoWave::square;
  p.lfos[1].rateHz=.01;route(p,amount,22);
  q=patch();q.oscillatorSectionGain=double(32+amount)/64;
  check(render(p)==render(q),"matrix LFO2 positive plateau adds one A36 step per signed depth unit");
  p.tiModulation.slots={};p.tiModulation.lfos[1].destination=22;
  p.tiModulation.lfos[1].amount=int8_t(amount);
  check(render(p)==render(q),"assignable LFO2 uses the same A36 scale as matrix LFO2");

  route(p,8);p.tiModulation.slots[1].source=28;
  p.tiModulation.slots[1].destinations[0]=22;p.tiModulation.slots[1].amounts[0]=4;
  q.oscillatorSectionGain=double(32+amount+16-4)/64;
  for(unsigned mode=0;mode<5;++mode)
   check(render(p,37,0,mode)==render(q,256,0,mode),"producer-specific A36 offsets sum before the curve");
 }
 for(unsigned lfo=0;lfo<2;++lfo){
  p=patch();p.tiModulation.lfos[lfo].destination=22;p.tiModulation.lfos[lfo].amount=32;p.lfos[lfo].rateHz=2;
  check(energy(render(p))>0,"each dedicated assignable LFO writer reaches section curve");
 }
 auto e=engine(p);std::vector<float> first,second;renderInto(*e,first,256);e->prepare(48000);renderInto(*e,second,256);check(first==second,"prepare resets control/source state reproducibly");
 check(!e->setTI2EnvelopeTables(envelopes())&&!e->setTI2OscillatorTables(oscillators()),"active source rejects resource replacement");
 bool rejected=false;try{e->prepare(44100);}catch(const std::invalid_argument&){rejected=true;}check(rejected,"existing oscillator resource rate contract is preserved");
#if !defined(VIRION_OSC_VOLUME_COMPAT_ONLY)
 for(unsigned raw=0;raw<128;++raw)check(ti2::oscillatorSectionCoefficientAtControl(envelopes(),int32_t(raw<<16))==ti2::oscillatorSectionCoefficient(envelopes(),raw),"integer controls retain exact existing section curve");
 check(ti2::oscillatorSectionCoefficientAtControl(envelopes(),-1)==0,"negative effective control clamps");
 check(ti2::oscillatorSectionGainAtControl(envelopes(),0x7fffff)==1,"positive effective control saturates at existing neutral curve");
#endif
 std::cout<<"PASS: routed section volume, independent static controls, scalar/paired-lane/paired-note/shared/split paths, source groups, depth/LFO writers, nulls, reset, block and allocation\n";
}

#endif // VIRION_OSC_VOLUME_FIXTURE_ONLY
