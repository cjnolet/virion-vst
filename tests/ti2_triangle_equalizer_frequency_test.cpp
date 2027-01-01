#define VIRION_PRESET_FEATURE_AUDIT 1
#define VIRION_EFFECTS_TEST_COUNTERS 1
#include <virion/engine.hpp>
#include <virion/ti2_equalizer_runtime.hpp>
#include <iomanip>
#include "allocation_probe.hpp"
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
 auto e=std::make_unique<virion::Engine>(48000.);auto o=oscillators();auto w=waves();
 virion::ti2::EnvelopeTables env;env.hasSustainSlope=true;env.attack.fill(16384);env.decay.fill(8192);env.hasLfoExponential=true;env.lfoExponential.fill(128);
 check(e->setTI2OscillatorTables(o)&&e->setTI2Waves(w)&&e->setTI2EnvelopeTables(env),"authored resource admission");
 const auto patch=[](unsigned lane,unsigned route,int amount){virion::Patch p;p.ti2OscillatorMix=p.tiModulation.enabled=true;p.lfos[lane].waveform=virion::LfoWave::triangle;p.tiModulation.lfos[lane].envelope=true;virion::ti2::equalizer::setParameters(p.effects,{{64,32,64,64,64,64,32}});if(route==2){p.tiModulation.lfos[lane].destination=118;p.tiModulation.lfos[lane].amount=std::int8_t(amount-64);}else {auto& s=p.tiModulation.slots[0];s.source=std::uint8_t((route?29:21)+lane);s.destinations[0]=118;s.amounts[0]=std::int8_t(amount-64);}return p;};
 bool rejected44100=false;try{e->prepare(44100.);}catch(const std::invalid_argument& error){rejected44100=std::string(error.what())=="TI2 oscillator adapter requires 48000 Hz";}check(rejected44100,"declared public rate admission restriction");
 unsigned engineCases=0,freshCases=0,historyCases=0;int freshMin=0,freshMax=0,historyMin=0,historyMax=0;unsigned freshNonexact=0,historyNonexact=0;double maxOffsetError=0.;
 const std::array<int,9> words{{0,1,511,512,513,4194303,4194304,8388096,8388607}};
 for(unsigned lane=0;lane<2;++lane)for(unsigned route=0;route<3;++route)for(int amount=0;amount<128;++amount){
  auto p=patch(lane,route,amount);check(e->setPatch(p),"authored rawEQ patch admission");std::array<std::array<double,128>,9> offsets{};std::array<int,9> sources{};
  const int depth=virion::ti2::matrixDepthWord(amount-64);
  for(unsigned i=0;i<words.size();++i){std::array<double,3> carrier{};carrier[lane]=double(words[i])/4194304.;const auto before=allocation_probe::allocations;allocation_probe::trackAllocations=true;offsets[i]=e->presetTIMatrixForAudit(carrier);allocation_probe::trackAllocations=false;check(allocation_probe::allocations==before,"EQ matrix control must not allocate");sources[i]=int(dsp_lab::sign_extend(std::uint32_t(route==1?std::min(8388607,words[i]+4194304):words[i])&0xfffe00u,24));const auto publishedDelta=dsp_lab::runtime::floorShiftClampI64x2<23,24>({std::int64_t(sources[i])*depth,0})[0];const double ideal=publishedDelta/8388608.;const double error=std::abs(offsets[i][118]-ideal);maxOffsetError=std::max(maxOffsetError,error);
   check(error<1e-15,"actual Engine rawEQ118 contribution has wrong Q23 offset units");
   ++engineCases;}
  for(unsigned rawBase=0;rawBase<128;++rawBase){auto fx=p.effects;fx.ti2EqMidFrequencyRaw=std::uint8_t(rawBase);virion::ti2::equalizer::Runtime runtime;runtime.setBase(fx,false);virion::ti2::MatrixTarget history(int(rawBase*65536));int oldSource=0;
   for(unsigned i=0;i<words.size();++i){const auto before=allocation_probe::allocations;allocation_probe::trackAllocations=true;runtime.setMatrix(offsets[i],true);allocation_probe::trackAllocations=false;check(allocation_probe::allocations==before,"EQ receiver must not allocate");const auto observed=runtime.controls()[3];for(unsigned axis:{0u,1u,2u,4u,5u,6u})check(runtime.controls()[axis]==int(virion::ti2::equalizer::parameter(fx,axis)*65536),"independent rawEQ axis changed");virion::ti2::MatrixTarget fresh(int(rawBase*65536));const int expected=fresh.replaceSource(0,sources[i],depth);const int residual=observed-expected;freshMin=std::min(freshMin,residual);freshMax=std::max(freshMax,residual);freshNonexact+=residual!=0;++freshCases;
    const int retained=i?history.replaceSource(oldSource,sources[i],depth):history.attach(sources[i],depth);oldSource=sources[i];const int h=observed-retained;historyMin=std::min(historyMin,h);historyMax=std::max(historyMax,h);historyNonexact+=h!=0;++historyCases;
    check(residual==0,"single rawEQ118 source must publish exact fresh Q16 words");check(h>=-1&&h<=0,"retained attach-rounding difference exceeds documented one-word scope");
   }
  }
 }
 std::cout<<std::setprecision(17)<<"{\"kind\":\"summary\",\"Engine_given_word_cases\":"<<engineCases<<",\"fresh_word_cases\":"<<freshCases<<",\"retained_source_cases\":"<<historyCases<<",\"max_offset_error\":"<<maxOffsetError<<",\"fresh_nonexact\":"<<freshNonexact<<",\"fresh_min\":"<<freshMin<<",\"fresh_max\":"<<freshMax<<",\"history_nonexact\":"<<historyNonexact<<",\"history_min\":"<<historyMin<<",\"history_max\":"<<historyMax<<"}\n";
 // Guards and unrelated destination119 retain the exact baseline quantities.
 unsigned outside=0;for(unsigned guard=0;guard<9;++guard){e->prepare(48000.);check(e->setTI2EffectResearchModels(guard==7),"negative research state");for(unsigned lane=0;lane<2;++lane)for(unsigned route=0;route<3;++route)for(int amount=0;amount<128;++amount){auto p=patch(lane,route,amount);if(guard==0)p.effects.ti2EqualizerRawValid=false;if(guard==1)p.ti2OscillatorMix=false;if(guard==2)p.tiModulation.enabled=false;if(guard==3)p.tiModulation.lfos[lane].envelope=false;if(guard==4)p.lfos[lane].waveform=virion::LfoWave::sine;if(guard==5){if(route==2)p.tiModulation.lfos[lane].destination=119;else p.tiModulation.slots[0].destinations[0]=119;}auto tables=env;if(guard==6)tables.hasLfoExponential=false;check(e->setTI2EnvelopeTables(tables)&&e->setPatch(p),"negative fixture admission");std::array<double,3> carrier{};carrier[lane]=.75;const auto offsets=e->presetTIMatrixForAudit(carrier,guard==8?.125:0.,lane);const double source=route==1?.875:.75;const double depth=route==2?virion::tiAssignableLfoStaticDepth(lane,guard==5?119:118,std::int8_t(amount-64)):(amount-64)/64.;const double expected=guard==2?0.:source*depth;check(offsets[guard==5?119:118]==expected,"outside EQ118 profile must retain its prior carrier and endpoint law");++outside;}}
 // Explicit fallback checks: retain the V1 real-product units when a
 // second118 writer or dynamic amount prevents single-source publication.
 {auto p=patch(1,0,127);p.tiModulation.lfos[1].destination=118;p.tiModulation.lfos[1].amount=63;check(e->setTI2EffectResearchModels(false)&&e->setTI2EnvelopeTables(env)&&e->setPatch(p),"mixed-writer setup");const auto offsets=e->presetTIMatrixForAudit({{0.,513./4194304.,0.}});const double expected=2.*(512./8388608.)*(8388607./8388608.);check(offsets[118]==expected,"mixed118 writers retain unquantized V1 unit fallback");}
 for(bool assigned:{false,true}){auto p=patch(1,assigned?2:0,127);auto& writer=p.tiModulation.slots[assigned?0:1];writer.source=19;writer.destinations[0]=assigned?101:82;writer.amounts[0]=1;check(e->setPatch(p),"dynamic-depth setup");const auto offsets=e->presetTIMatrixForAudit({{0.,513./4194304.,0.}});check(offsets[118]==512./8388608.,"dynamic118 depth retains V1 units and effective-depth clamp");}
 check(engineCases==6912&&freshCases==884736&&historyCases==884736&&outside==6912,"declared actual Engine andRuntime cells");std::cerr<<"PASS actualEngine6912 Runtimefresh884736 retainedsource884736 outside6912 noaudio/nooriginal\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
