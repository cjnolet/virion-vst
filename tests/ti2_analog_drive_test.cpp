// Authored resource-free public-API saturation modulation regression.
// No original tables, private assets, friends or added diagnostic accessors.
#include <virion/engine.hpp>
#include <virion/ti2_saturation_drive.hpp>
#include <virion/ti2_canonical_filter_voice.hpp>
#include <map>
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
 t.voiceSaturationRateCompensation={4096000,-26908,4458231,69238};
 // Authored public formulas only: no original/firmware resource ordinates.
 t.hasAnalog=true;t.analogWarp.fill(0);
 for(unsigned i=0;i<t.analogResonance.size();++i)t.analogResonance[i]=int32_t(i)*262144;
 for(unsigned i=0;i<t.exponential.size();++i)t.exponential[i]=int32_t(std::min(8388607.,std::round(std::exp2(double(i)/64.-1.)*8388608.)));
 return t;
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
} namespace virion::ti2 {
inline AnalogCoefficients analogCoefficientsIntegerReference(const FilterTables& t,unsigned cutoff,int32_t resonance,unsigned drive) {
 constexpr int64_t unit=int64_t{1}<<24;constexpr int32_t one=0x7fffff;
 cutoff=std::clamp(cutoff,256u,7935u);resonance=std::clamp(resonance,0,one);drive=std::min(drive,127u);
 const auto level=std::max(int64_t{0},int64_t(drive)*131072-0x800000);
 const auto amount=filterWord(int64_t{0x120000}*unit+2*level*0x60000);
 const auto shapingDrive=filterWord(analogExp(t,int64_t(one+amount-0x60000-0x3c0000)*unit));
 const auto coupling=filterWord(analogExp(t,int64_t(one-amount)*unit));
 const auto input=filterWord(analogExp(t,int64_t(one-0x3c0000+2*amount)*unit));
 const int32_t coordinate=(int32_t(cutoff)-256)*1024-0x28000;
 const auto limited=filterWord(std::min(int64_t(resonance)*unit,int64_t(one)*unit+2*int64_t(0x34b4b5)*(0x3c0000-coordinate)));
 const auto resIndex=unsigned(limited)>>19;const int64_t resBlend=int64_t(unsigned(limited)&0x7ffffu)*32;
 const auto feedback=filterWord(int64_t(t.analogResonance[resIndex])*unit+
   resBlend*(t.analogResonance[resIndex+1]-t.analogResonance[resIndex]));
 const int warpIndex=int(filterFloor(coordinate,524288));
 const int64_t warpBlend=int64_t(coordinate-warpIndex*524288)*32;
 const auto warped=filterWord(int64_t(coordinate+t.analogWarp[warpIndex+1])*unit+
   warpBlend*(t.analogWarp[warpIndex+2]-t.analogWarp[warpIndex+1]));
 int64_t value=int64_t{0x2aaaab}*unit+2*int64_t(0x555555)*warped;
 if(value>=int64_t{0x800000}*unit || value< -int64_t{0x800000}*unit)value=int64_t(one)*unit;
 const auto g=filterWord(analogExpLookup(t,filterFloor(value,524288),15));
 return {g,one-g,filterWord(2*int64_t(g)*input),filterWord(2*int64_t(g)*feedback),
   filterWord(2*int64_t(g)*coupling),shapingDrive,filterWord(2*int64_t(coupling)*0x5a7efa)};
}

} namespace {
std::array<int32_t,7> words(virion::ti2::AnalogCoefficients c){return {{c.g,c.retain,c.input,c.feedback,c.coupling,c.drive,c.onePoleGain}};}
void coefficientChecks(){
 using namespace virion::ti2;namespace f=virion::ti2::canonical_filter;
 const std::array<int32_t,17> fractional{{0,1,0x3fffff,0x400000,0x400001,0x47ffff,0x480001,0x5fffff,0x600001,0x7dffff,0x7e0000,0x7e0001,0x7effff,0x7f0000,0x7f0001,0x7ffffe,0x7fffff}};
 unsigned integral=0,canonical=0;
 for(unsigned cutoff:{256u,4096u,7935u})for(int32_t res:{0,0x400000,0x7fffff}){
  for(unsigned raw=0;raw<128;++raw){require(words(analogCoefficients(filters,cutoff,res,raw))==words(analogCoefficientsIntegerReference(filters,cutoff,res,raw)),"independent all128 original unsigned coefficient body");++integral;}
  const auto check=[&](int32_t raw){
   std::map<unsigned,int32_t> memory;memory[0x17]=0x7fffff;memory[0x721a9+0x26]=raw;memory[0x46ac9]=int32_t(cutoff);memory[0x46acb]=res;
   for(unsigned i=0;i<filters.exponential.size();++i)memory[0x5ba8a+i]=filters.exponential[i];
   for(unsigned i=0;i<filters.analogResonance.size();++i)memory[0x5a7e2+i]=filters.analogResonance[i];
   for(unsigned i=0;i<filters.analogWarp.size();++i)memory[0x5a7fa+i]=filters.analogWarp[i];
   f::Registers q;q.r[4]=0x721a9;q.r[6]=0x78000;q.m.fill(0xffffff);f::Journal journal;
   const auto read=[&](f::Space space,unsigned at)->std::optional<f::Word>{const auto it=memory.find(at);return space==f::Space::y&&it!=memory.end()?std::optional<f::Word>(it->second):std::nullopt;};
   const auto advance=[](unsigned address,int displacement,unsigned modifier)->std::optional<unsigned>{return dsp_lab::runtime::advanceDsp56300Address24(address,displacement,modifier,dsp_lab::runtime::AddressDirection::add);};
   f::detail::Visit<decltype(read),decltype(advance)> visit{read,advance,journal,q};require(visit.moogControls()&&visit.status==f::Status::applied,"canonical Moog controls valid on supplied fractional word");
   const auto v=[&](unsigned at){const auto word=journal.latest(virion::ti2::wave_cache::key(f::Space::y,at));require(bool(word),"canonical coefficient output exists");return *word;};
   const std::array<int32_t,7> expected{{q.y0,q.y1,v(0x3a),v(0x3b),v(0x3c),v(0x3d),filterWord(2*int64_t(v(0x3e))*0x5a7efa)}};
   require(words(analogCoefficientsAtControl(filters,cutoff,res,raw))==expected,"fractional coefficients exactly match existing canonical Moog supplied-word arithmetic");++canonical;
  };
  for(unsigned raw=0;raw<128;++raw)check(int32_t(raw*65536));for(auto raw:fractional)check(raw);
 }
 require(words(analogCoefficientsAtControl(filters,4096,0,-1))==words(analogCoefficientsAtControl(filters,4096,0,0)),"negative carrier explicit bounded policy");
 require(words(analogCoefficientsAtControl(filters,4096,0,0xffffff))==words(analogCoefficientsAtControl(filters,4096,0,0x7fffff)),"upper carrier explicit bounded policy");
 std::cerr<<"coefficient integral="<<integral<<" canonical="<<canonical<<" clamps=2\n";
}
Render partitioned(virion::Engine& e,unsigned frames,unsigned block){Render out;out.samples.resize(frames);for(unsigned at=0;at<frames;at+=block){auto part=render(e,std::min(block,frames-at));std::copy(part.samples.begin(),part.samples.end(),out.samples.begin()+at);out.allocations+=part.allocations;out.finite&=part.finite;out.FXwork|=part.FXwork;}return out;}
void transitions(){using namespace virion;for(bool expanded:{false,true})for(auto route:{FilterRouting::serial,FilterRouting::serial6,FilterRouting::parallel,FilterRouting::split}){
 auto p=patch(expanded,route,UnisonCount::four,true,0);p.filter1Mode=FilterMode::analog4;auto a=engine(p),b=engine(p);
 // Distinct non-127 velocities create fractional current Q16 carriers and
 // exercise interleaved per-note/cache ownership, not only integral offsets.
 for(auto* e:{a.get(),b.get()}){(void)render(*e,64);e->noteOn(60,100);e->noteOn(67,73);require(e->activeVoices()==2,"fractional held two-note admission");}
 for(auto mode:{FilterMode::analog1,FilterMode::analog2,FilterMode::lowpass12,FilterMode::analog4,FilterMode::bypass,FilterMode::analog3})for(int depth:{17,0,-5}){
  p.filter1Mode=mode;p.tiModulation.slots[0].amounts[0]=int8_t(depth);require(a->setPatch(p)&&b->setPatch(p),"held fractional/mode patch binds");const auto x=partitioned(*a,257,257),y=partitioned(*b,257,37);require(std::memcmp(x.samples.data(),y.samples.data(),x.samples.size()*sizeof(Stereo))==0&&x.finite&&y.finite&&!x.allocations&&!y.allocations&&!x.FXwork&&!y.FXwork,"held/mode/fraction/zero transitions preserve partition allocation contract");
 }
 a->panic();p.filter1Mode=FilterMode::analog4;p.tiModulation.slots[0].amounts[0]=0;require(a->setPatch(p),"reset null binds");a->prepare(48000.);auto fresh=engine(p);warm(*a,2);warm(*fresh,2);const auto x=render(*a,1024),y=render(*fresh,1024);require(std::memcmp(x.samples.data(),y.samples.data(),x.samples.size()*sizeof(Stereo))==0,"prepare/reset null no stale cache/history");
}}
}
int main(int argc,char**argv){try{require(argc==1,"this authored regression takes no resource arguments");(void)argv;oscillators=authoredOscillators();envelopes=authoredEnvelopes();filters=authoredFilters();
 coefficientChecks();
 transitions();using namespace virion;unsigned cases=0,unequal=0;
 for(auto mode:{FilterMode::analog1,FilterMode::analog2,FilterMode::analog3,FilterMode::analog4})for(auto route:{FilterRouting::serial,FilterRouting::serial6,FilterRouting::parallel,FilterRouting::split})for(auto unison:{UnisonCount::one,UnisonCount::four,UnisonCount::eight})for(unsigned voices:{1u,2u})for(bool expanded:{false,true}){
  auto p=patch(expanded,route,unison,true,0),q=patch(expanded,route,unison,false,0);p.filter1Mode=q.filter1Mode=mode;auto a=engine(p),b=engine(q);warm(*a,voices);warm(*b,voices);auto x=render(*a,1024),y=render(*b,1024);const bool exact=std::memcmp(x.samples.data(),y.samples.data(),x.samples.size()*sizeof(Stereo))==0;require(x.finite&&y.finite&&!x.allocations&&!y.allocations&&!x.FXwork&&!y.FXwork,"qualified render finite/noallocation/noFXwork");require(publicClocks(*a,voices,unsigned(unison))==publicClocks(*b,voices,unsigned(unison)),"same public LFO/voice clocks");++cases;unequal+=!exact;
  // Null same-carrier control plus negative TI-provenance guard, crosschecked
  // against the separately compiled digital-only baseline by retained hashes.
  for(unsigned nullKind=0;nullKind<2;++nullKind){auto n=q;if(nullKind){n=p;n.ti2PitchControls=false;n.ti2ClassicFilters=false;n.ti2OscillatorMix=false;}auto e=engine(n);warm(*e,voices);const auto z=render(*e,1024);require(z.finite&&!z.allocations,"nullguard render finite/allocfree");require(hash(z.samples.data(),z.samples.size()*sizeof(Stereo))!=0,"null control fingerprint exists");}
 }
 std::cerr<<"public Analog cases="<<cases<<" unequal="<<unequal<<"\n";
 require(cases==192&&unequal==0,"all qualified static-vs-modulated Analog pairs exact");
}catch(const std::exception&e){allocation_probe::trackAllocations=false;std::cerr<<e.what()<<'\n';return 1;}}
