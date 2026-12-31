// Authored resource-free public-API saturation modulation regression.
// No original tables, private assets, friends or added diagnostic accessors.
#include <virion/engine.hpp>
#include <virion/ti2_saturation_drive.hpp>
#include "allocation_probe.hpp"
#include <cstring>
#include <fstream>
#include <functional>
#include <string_view>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <vector>
namespace {
virion::ti2::OscillatorTables oscillators;virion::ti2::EnvelopeTables envelopes;virion::ti2::FilterTables filters;
virion::ti2::OscillatorTables authoredOscillators(){
 virion::ti2::OscillatorTables t;t.hasMix=t.hasClassic=true;
 t.mixProfile={0x600000,0x600000,-0x200000,0x600000,-0x600000,0x200000};
 t.classicSamples={-4194304,0,4194304,0,-4194304,0};
 for(auto& w:t.classic){w.center=32;w.scale=32;}
 for(unsigned i=0;i<t.exponential.size();++i)t.exponential[i]=int32_t(std::min(8388607.,std::round(std::exp2(double(i)/64-1)*8388608.)));
 for(unsigned i=0;i<t.density.size();++i)t.density[i]=int32_t(std::min(8388607u,i*2097152u));
 for(unsigned i=0;i<t.spread.size();++i)t.spread[i]=int32_t(std::min(8388607u,i*262144u));return t;
}
virion::ti2::EnvelopeTables authoredEnvelopes(){
 virion::ti2::EnvelopeTables t;t.hasSustainSlope=true;t.attack.fill(16384);t.decay.fill(8192);
 for(unsigned i=0;i<t.sustain.size();++i)t.sustain[i]=int32_t(int64_t(i)*i*0x7fffff/1024);return t;
}
virion::ti2::FilterTables authoredFilters(){
 virion::ti2::FilterTables t;for(auto& gain:t.gain)gain.fill(0x600000);
 for(unsigned i=0;i<t.frequency.size();++i)t.frequency[i]=int32_t(i)*32768;
 t.hasFullVoiceSaturation=t.hasParallelShaper=t.hasSerialDigital=t.hasSerialSoft=t.hasParallelMix=t.hasHardVoiceSaturation=true;
 for(unsigned i=0;i<9;++i){
  t.balanceCurve[i]=int32_t(-8388608+2097152*int(i));
  t.hardInputGain[i]=1048576+262144*int32_t(i);t.hardOutputGain[i]=4194304-131072*int32_t(i);
  t.shaperOutputGain[i]=4194304-262144*int32_t(i);t.digitalOutputGain[i]=2097152-65536*int32_t(i);
  t.voiceSaturationBitGain[i]=131072-1024*int32_t(i);
  for(unsigned mode=0;mode<3;++mode)t.softerOutputGain[mode][i]=4194304-int32_t((mode+1)*65536*i);
 }
 t.balanceCurve.back()=8388607;t.parallelProfile={1048576,2097152,0,2097152,-1048576,0};
 for(int i=-256;i<=257;++i){t.hardCurve[unsigned(i+256)]=131072*std::clamp(i,-4,4);
  for(unsigned mode=0;mode<3;++mode)t.softerCurve[mode][unsigned(i+256)]=int32_t((mode+1)*32768)*std::clamp(i,-5,5);}
 for(int i=-64;i<=65;++i)t.shaperCurve[unsigned(i+64)]=131072*std::clamp(i,-4,4);
 for(unsigned i=0;i<t.voiceSaturationRate.size();++i)t.voiceSaturationRate[i]=65536+65536*int32_t(i);
 for(unsigned i=0;i<32;++i){t.voiceSaturationFilter[2*i]=4194304-32768*int32_t(i);t.voiceSaturationFilter[2*i+1]=131072+32768*int32_t(i);}
 t.voiceSaturationRateCompensation={4096000,-26908,4458231,69238};return t;
}

void require(bool b,const char* message){if(!b)throw std::runtime_error(message);}
std::uint64_t hash(const void*p,std::size_t n){return std::hash<std::string_view>{}(std::string_view(static_cast<const char*>(p),n));}
virion::Patch patch(bool expanded,virion::FilterRouting routing,virion::UnisonCount unison,bool routed,unsigned sat){
 using namespace virion;Patch p;p.oscillator1=Waveform::saw;p.oscillator2=Waveform::pulse;p.oscillatorMix=.35;
 p.ti2PitchControls=p.ti2OscillatorMix=p.ti2ClassicFilters=p.ti2Serial6=true;p.tiModulation.enabled=true;
 p.effects.expanded=expanded;p.oscillatorSectionGain=(routed?48.:80.)/64.;p.amplitude={0,0,1,.01};p.amplitudeVelocityAmount=0;
 p.filter1Mode=p.filter2Mode=FilterMode::lowpass12;p.filterRouting=routing;p.filterSaturation=std::uint8_t(sat);
 p.cutoffHz=5000;p.cutoff2Hz=7000;p.resonanceQ=p.resonance2Q=.707;p.unison=unison;p.gain=.05;
 p.tiModulation.slots[0].source=24;p.tiModulation.slots[0].destinations[0]=22;p.tiModulation.slots[0].amounts[0]=routed?16:0;return p;
}
std::unique_ptr<virion::Engine> engine(const virion::Patch&p){auto e=std::make_unique<virion::Engine>(48000.);
 require(e->setSharedUnisonFilter(true)&&e->setNeonVoiceBatching(virion::Engine::supportsNeonVoiceBatching()),"MPC setup");
 require(e->setTI2OscillatorTables(oscillators)&&e->setTI2EnvelopeTables(envelopes)&&e->setTI2FilterTables(filters),"resources");
 require(!p.effects.ti2EqualizerRawValid&&!p.effects.ti2CharacterRawValid&&e->setPatch(p),"native synthetic public admission");e->prepare(48000.);return e;}
struct Render {std::vector<virion::Stereo> samples;std::size_t allocations=0;bool finite=true,FXwork=false;};
Render render(virion::Engine&e,unsigned frames){Render r;r.samples.resize(frames);const auto a=allocation_probe::allocations;allocation_probe::trackAllocations=true;
 e.renderVoiceBank(r.samples.data(),frames);allocation_probe::trackAllocations=false;r.allocations=allocation_probe::allocations-a;
 for(const auto&x:r.samples)r.finite=r.finite&&std::isfinite(x.left)&&std::isfinite(x.right);
 for(auto n:e.presetEffectWorkForAudit())r.FXwork=r.FXwork||n!=0;return r;}
void warm(virion::Engine&e,unsigned voices){(void)render(e,64);e.noteOn(60,127);if(voices==2)e.noteOn(67,127);require(e.activeVoices()==voices,"note admission");}
// Existing PUBLIC audit accessors only. This is a bounded LFO/initial-word/
// active/order snapshot, NOT inaccessible oscillator/envelope/tick state.
std::string publicClocks(const virion::Engine&e,unsigned voices,unsigned lanes){std::ostringstream s;s<<std::hexfloat<<e.activeVoices()<<':'<<e.sourcePhaseRoutingMask()<<':';
 for(unsigned v=0;v<voices;++v){s<<e.presetInitialPhaseWordForAudit(v)<<':';for(unsigned l=0;l<lanes;++l)for(unsigned n=0;n<3;++n)s<<e.presetLaneLfoPhaseForAudit(v,l,n)<<':';}
 for(int note:{60,67}){const auto o=e.oldestBankKeyOrder(note);s<<(o?*o:0)<<':';}return s.str();}
void fractionalLawChecks(){
 using namespace virion::ti2;FilterTables t;
 t.hardInputGain={100,201,303,406,510,615,721,828,936};
 for(unsigned i=0;i<9;++i){for(unsigned mode=1;mode<=3;++mode)t.softerOutputGain[mode-1][i]=int32_t(1000+100*mode-17*i);
  t.hardOutputGain[i]=int32_t(2000-19*i);t.digitalOutputGain[i]=int32_t(3000-23*i);t.shaperOutputGain[i]=int32_t(4000-29*i);}
 const auto expected=[](const auto& nodes,int32_t raw){
  const int64_t bounded=std::clamp<int64_t>(raw,0,0x7fffff),delta=std::max<int64_t>(bounded-0x400000,0),span=8*65536;
  const unsigned index=unsigned(std::min<int64_t>(delta/span,7));
  return int32_t(((span-delta%span)*nodes[index]+delta%span*nodes[index+1])/span);
 };
 for(unsigned mode=1;mode<=6;++mode){const auto& post=mode<=3?t.softerOutputGain[mode-1]:mode==4?t.hardOutputGain:mode==5?t.digitalOutputGain:t.shaperOutputGain;
  for(int32_t raw:{-1,0,0x3fffff,0x400000,0x400001,0x47ffff,0x480000,0x480001,0x4fffff,0x7effff,0x7f0000,0x7fffff,0xffffff}){
   const auto d=voiceSaturationDriveAtControl(t,mode,raw);require(d.pre==expected(t.hardInputGain,raw)&&d.post==expected(post,raw),"mode-specific fractional drive law and bounds");}
  for(unsigned raw=0;raw<128;++raw){const auto old=voiceSaturationDrive(t,post,raw),now=voiceSaturationDriveAtControl(t,mode,int32_t(raw<<16));require(old.pre==now.pre&&old.post==now.post,"all integer controls retain static paired law");}
 }
 for(unsigned raw=0;raw<128;++raw){const auto a=rectifierVoiceSaturationDrive(raw),b=rectifierVoiceSaturationDriveQ16(int64_t(raw)<<16);require(a.pre==b.pre&&a.positive==b.positive,"Rectifier integral compatibility");}
 const auto lo=rectifierVoiceSaturationDriveQ16(-1),zero=rectifierVoiceSaturationDrive(0),hi=rectifierVoiceSaturationDriveQ16(0xffffff),edge=rectifierVoiceSaturationDriveQ16(0x7fffff);
 require(lo.pre==zero.pre&&lo.positive==zero.positive&&hi.pre==edge.pre&&hi.positive==edge.positive,"Rectifier bounded input policy");
 // Literal positive fractional vectors from the independently checked Q16 law.
 for(const auto& row:std::array<std::array<int64_t,3>,4>{{{{0x400001,4194305,8388604}},{{0x480001,4718593,6291452}},{{0x7e8000,8323072,-8126464}},{{0x7fffff,8388607,-8388608}}}}){
  const auto d=rectifierVoiceSaturationDriveQ16(row[0]);require(d.pre==row[1]&&d.positive==row[2],"Rectifier literal fractional prefix words");}
}
Render partitioned(virion::Engine& e,unsigned frames,unsigned block){
 Render out;out.samples.resize(frames);
 for(unsigned at=0;at<frames;at+=block){auto part=render(e,std::min(block,frames-at));std::copy(part.samples.begin(),part.samples.end(),out.samples.begin()+at);out.allocations+=part.allocations;out.finite&=part.finite;out.FXwork|=part.FXwork;}return out;
}
void retainedTransitionChecks(){
 using namespace virion;
 for(auto route:{FilterRouting::serial,FilterRouting::serial6,FilterRouting::parallel,FilterRouting::split})for(bool expanded:{false,true}){
  auto p=patch(expanded,route,UnisonCount::four,true,1);auto a=engine(p),b=engine(p);warm(*a,2);warm(*b,2);
  for(unsigned mode=0;mode<=14;++mode)for(unsigned stage=0;stage<3;++stage){
   p.filterSaturation=uint8_t(mode);p.tiModulation.slots[0].amounts[0]=stage==1?0:16;
   require(a->setPatch(p)&&b->setPatch(p),"held mode and zero-offset transition binds");
   const auto x=partitioned(*a,257,257),y=partitioned(*b,257,37);
   require(std::memcmp(x.samples.data(),y.samples.data(),x.samples.size()*sizeof(virion::Stereo))==0&&x.finite&&y.finite&&!x.allocations&&!y.allocations&&!x.FXwork&&!y.FXwork,"held mode/null transitions retain callback partition and allocation contract");
  }
  // Recycle an already-used voice bank after a dynamic drive, then compare the
  // zero-offset patch with a genuinely fresh bank. No stale prepared drive may survive.
  a->panic();p.tiModulation.slots[0].amounts[0]=0;require(a->setPatch(p),"null reset patch binds");a->prepare(48000.);auto fresh=engine(p);warm(*a,2);warm(*fresh,2);
  const auto x=render(*a,1024),y=render(*fresh,1024);require(std::memcmp(x.samples.data(),y.samples.data(),x.samples.size()*sizeof(virion::Stereo))==0,"prepare clears dynamic saturation state for zero-offset reuse");
 }
}

}
int main(int argc,char**argv){try{if(argc>2)return 2;oscillators=authoredOscillators();envelopes=authoredEnvelopes();filters=authoredFilters();fractionalLawChecks();retainedTransitionChecks();std::ofstream file;if(argc==2)file.open(argv[1]);std::ostringstream discarded;std::ostream& out=argc==2?static_cast<std::ostream&>(file):static_cast<std::ostream&>(discarded);unsigned rows=0,mismatches=0,nonfinite=0,allocating=0,clockmismatches=0,fxwork=0;std::array<unsigned,15> modeCases{},modeMismatches{};
 for(unsigned sat=0;sat<=14;++sat)for(auto routing:{virion::FilterRouting::serial,virion::FilterRouting::serial6,virion::FilterRouting::parallel,virion::FilterRouting::split})for(auto unison:{virion::UnisonCount::one,virion::UnisonCount::four,virion::UnisonCount::eight})for(unsigned voices:{1u,2u})for(bool expanded:{false,true}){
  const auto p=patch(expanded,routing,unison,true,sat),q=patch(expanded,routing,unison,false,sat);auto a=engine(p),b=engine(q);warm(*a,voices);warm(*b,voices);auto x=render(*a,1024),y=render(*b,1024);const bool exact=std::memcmp(x.samples.data(),y.samples.data(),x.samples.size()*sizeof(virion::Stereo))==0;
  const unsigned lanes=unsigned(unison);const auto ac=publicClocks(*a,voices,lanes),bc=publicClocks(*b,voices,lanes);const bool clocks=ac==bc;double peak=0,error=0,energy=0;
  for(unsigned i=0;i<x.samples.size();++i)for(unsigned c=0;c<2;++c){const auto av=c?x.samples[i].right:x.samples[i].left,bv=c?y.samples[i].right:y.samples[i].left;peak=std::max(peak,std::abs(av-bv));error+=(av-bv)*(av-bv);energy+=bv*bv;}
  const bool finite=x.finite&&y.finite;out<<std::setprecision(17)<<"{\"sat\":"<<sat<<",\"route\":"<<unsigned(routing)<<",\"unison_enum\":"<<unsigned(unison)<<",\"voices\":"<<voices<<",\"expanded\":"<<expanded<<",\"exact\":"<<exact<<",\"finite\":"<<finite<<",\"allocations\":"<<x.allocations+y.allocations<<",\"public_clocks_exact\":"<<clocks<<",\"FXwork\":"<<(x.FXwork||y.FXwork)<<",\"max_abs_error\":"<<peak<<",\"error_energy\":"<<error<<",\"static_energy\":"<<energy<<",\"modulated_hash\":"<<hash(x.samples.data(),x.samples.size()*sizeof(virion::Stereo))<<",\"static_hash\":"<<hash(y.samples.data(),y.samples.size()*sizeof(virion::Stereo))<<",\"clock_hash\":"<<hash(ac.data(),ac.size())<<"}\n";out.flush();
  ++rows;++modeCases[sat];mismatches+=!exact;modeMismatches[sat]+=!exact;nonfinite+=!finite;allocating+=(x.allocations+y.allocations)!=0;clockmismatches+=!clocks;fxwork+=x.FXwork||y.FXwork;
 }
 std::cout<<"{\"status\":\"COMPLETE_PUBLIC_SAT_DIAGNOSTIC_EXPECTED_MISMATCHES_RETAINED\",\"rows\":"<<rows<<",\"mismatches\":"<<mismatches<<",\"nonfinite_rows\":"<<nonfinite<<",\"allocation_rows\":"<<allocating<<",\"public_clock_mismatches\":"<<clockmismatches<<",\"FX_work_rows\":"<<fxwork<<",\"by_mode\":[";for(unsigned s=0;s<15;++s){if(s)std::cout<<',';std::cout<<"["<<s<<','<<modeCases[s]<<','<<modeMismatches[s]<<"]";}std::cout<<"],\"original_calls\":0,\"WAV_files\":0}\n";return rows==720 && mismatches==0 && !nonfinite && !allocating && !clockmismatches && !fxwork?0:3;
 }catch(const std::exception&e){allocation_probe::trackAllocations=false;std::cerr<<e.what()<<'\n';return 1;}}
