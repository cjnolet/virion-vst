#define VIRION_EFFECTS_TEST_COUNTERS 1
#define VIRION_PRESET_FEATURE_AUDIT 1
// Authored resource-free LFO1 S&H section-source lifecycle regression.
#include <virion/engine.hpp>
#include <virion/ti2_lfo1_section_source.hpp>
#include <virion/virus_import.hpp>
#include <fstream>
#include <sstream>
#include <string>
#include "allocation_probe.hpp"
#include <iostream>
#include <stdexcept>
#include <cstring>
#include <memory>
#include <vector>
namespace {
void check(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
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

struct Output {std::vector<virion::Stereo> audio;bool finite=true;std::size_t allocations=0;};
std::uint64_t hashBytes(const void* p,std::size_t count){std::uint64_t h=1469598103934665603ULL;const auto* b=static_cast<const unsigned char*>(p);for(std::size_t i=0;i<count;++i){h^=b[i];h*=1099511628211ULL;}return h;}
std::vector<virion::Patch> configs;
virion::ti2::EnvelopeTables actualEnvelope;
bool version5=false;
virion::Patch patch(unsigned profile,unsigned lanes,bool sync){using namespace virion;Patch p;
 p.oscillator1=Waveform::saw;p.oscillator2=Waveform::pulse;p.oscillatorMix=.35;p.gain=.1;
 p.ti2OscillatorMix=true;p.tiModulation.enabled=true;p.effects.expanded=true;
 p.oscillatorSectionGain=80./64.;p.amplitude={0,0,1,.01};p.amplitudeVelocityAmount=0;
 p.filter1Mode=p.filter2Mode=FilterMode::bypass;p.unison=static_cast<UnisonCount>(lanes);
 if(profile<21){p.tiModulation=configs[profile].tiModulation;p.lfos=configs[profile].lfos;return p;}
 p.lfos[1].waveform=LfoWave::triangle;p.lfos[1].rateHz=40.;p.lfos[1].tempoSync=sync;p.lfos[1].beatsPerCycle=.0625;
 auto& l=p.tiModulation.lfos[1];l.envelope=true;l.destination=22;l.amount=40;l.contour=-20;
 switch(profile){
 case 22:l.amount=0;break;
 case 23:l.destination=0;break;
 case 24:l.envelope=false;break;
 case 25:p.lfos[1].waveform=LfoWave::sine;break;
 case 26:p.ti2OscillatorMix=false;break;
 case 27:l.fade=1;break;
 case 28:l.keyFollow=127;break;
 case 29:l.destination=0;p.tiModulation.slots[0].source=30;p.tiModulation.slots[0].destinations[0]=22;p.tiModulation.slots[0].amounts[0]=32;break;
 case 30:p.tiModulation.slots[0].source=24;p.tiModulation.slots[0].destinations[0]=51;p.tiModulation.slots[0].amounts[0]=16;break;
 case 31:p.lfos[0]=p.lfos[1];p.tiModulation.lfos[0]=l;l.destination=0;break;
 case 32:p.lfos[0]=p.lfos[1];p.tiModulation.lfos[0]=l;p.tiModulation.lfos[0].destination=0;l.destination=0;p.tiModulation.slots[0].source=21;p.tiModulation.slots[0].destinations[0]=22;p.tiModulation.slots[0].amounts[0]=63;break;
 case 33:p.lfos[0]=p.lfos[1];p.tiModulation.lfos[0]=l;p.tiModulation.lfos[0].destination=0;l.destination=0;p.tiModulation.slots[0].source=29;p.tiModulation.slots[0].destinations[0]=22;p.tiModulation.slots[0].amounts[0]=63;break;
 default:break;
 }return p;
}
std::unique_ptr<virion::Engine> engine(const virion::Patch& p,double rate){auto e=std::make_unique<virion::Engine>(rate);auto o=authoredOscillators();auto v=authoredEnvelopes();if(version5){v.lfoExponential=actualEnvelope.lfoExponential;v.hasLfoExponential=true;}check(e->setTI2OscillatorTables(o)&&e->setTI2EnvelopeTables(v)&&e->setSharedUnisonFilter(true)&&e->setPatch(p),"authored resources and patch bind");e->prepare(rate);e->setTempo(120.);return e;}
Output render(virion::Engine&e,unsigned frames,unsigned block){Output out;out.audio.resize(frames);auto before=allocation_probe::allocations;allocation_probe::trackAllocations=true;for(unsigned at=0;at<frames;at+=block)e.renderVoiceBank(out.audio.data()+at,std::min(block,frames-at));allocation_probe::trackAllocations=false;out.allocations=allocation_probe::allocations-before;for(const auto& v:out.audio)out.finite&=std::isfinite(v.left)&&std::isfinite(v.right);return out;}
std::uint64_t clocks(const virion::Engine&e,unsigned lanes){std::vector<double> values;values.push_back(e.activeVoices());for(unsigned lane=0;lane<lanes;++lane){const auto l=e.presetLaneLfoValuesForAudit(0,lane);for(unsigned i=0;i<3;++i){(void)l;values.push_back(e.presetLaneLfoPhaseForAudit(0,lane,i));}}return hashBytes(values.data(),values.size()*sizeof(double));}
}
int main(){try{
 // Authored word resources only; no firmware, original data or external files.
 actualEnvelope.hasLfoExponential=true;actualEnvelope.lfoExponential.fill(128);
 // Canonical equality and endpoint paths deliberately differ from a geometric
 // triangle and from a generic (v+1)/2 transform.
 const auto at=[](int phase,int contour){std::array<std::int32_t,110> curve{};curve.fill(128);return virion::ti2::lfo_words::triangleAtGivenPhase(phase,contour,curve);};
 for(const auto& point:std::array<std::array<int,4>,5>{{{{-8388608,4194304,-4194304,0}},{{-4194304,4194304,-2097152,2097152}},{{0,4194304,0,4194304}},{{4194304,4194304,-2097152,2097152}},{{8388607,4194304,-4194304,0}}}}){const auto r=at(point[0],point[1]);check(r.bipolar==point[2]&&r.unipolar==point[3],"authored Triangle anchor");}
 {const auto r=at(-8388608,0);check(r.bipolar==4194304&&r.unipolar==8388607,"zero-contour equality endpoint");}
 {const auto r=at(8388606,8388607);check(r.bipolar==-4194303&&r.unipolar==1,"maximum-contour equality endpoint");}
 // Actual main and alias carrier scales intentionally differ before section22.
 for(int word:{0,1,511,512,4194304,6422528,8388607}){const auto masked=[](int q){return int(dsp_lab::sign_extend(std::uint32_t(q)&0xfffe00u,24));};const int main=masked(word),alias=masked(std::min(8388607,word+4194304));check(alias>=main,"authored alias is not the same source");for(int amount=0;amount<128;++amount){const int depth=virion::ti2::matrixDepthWord(amount-64);for(bool useAlias:{false,true}){const int q=useAlias?alias:main;virion::ti2::MatrixTarget original(64*65536);const int coordinate=original.replaceSource(0,q,depth);const double carrier=double(q)/(useAlias?8388608.:4194304.);const double source=carrier*(useAlias?1.:.5);check(coordinate==int(std::clamp(std::floor(64*65536.+source*depth),0.,8388607.)),"main/alias receiver units");}}}
 // Version4/5 authored format, optional section, bounds and atomic rejection.
 const auto format=[](unsigned version){std::ostringstream out;out<<"VirionEnvelopeTables "<<version<<" 37\nattack\n";for(int i=0;i<33;++i)out<<16384<<' ';out<<"\ndecay\n";for(int i=0;i<37;++i)out<<8192<<' ';out<<"\nsustain\n";for(int i=0;i<33;++i)out<<i<<' ';out<<"\nvelocityGuard -123\nlfoKeyfollow\n";for(int i=0;i<25;++i)out<<(i<=16?i*32768:524288+(i-16)*32768)<<' ';if(version==5){out<<"\nlfoExponential\n";for(int i=0;i<110;++i)out<<(i==0?-8388608:i==109?8388607:128)<<' ';}return out.str();};
 virion::ti2::EnvelopeTables v4,v5;std::string error;{std::istringstream a(format(4)),b(format(5));check(virion::ti2::loadEnvelopeTables(a,v4,&error)&&virion::ti2::loadEnvelopeTables(b,v5,&error),"authored formats parse");check(!v4.hasLfoExponential&&v5.hasLfoExponential&&v5.lfoExponential.front()==-8388608&&v5.lfoExponential.back()==8388607,"v5 words roundtrip");check(v4.attack==v5.attack&&v4.decay==v5.decay&&v4.sustain==v5.sustain&&v4.lfoKeyfollow==v5.lfoKeyfollow&&v4.velocityGuard==v5.velocityGuard,"old core changed");}
 for(unsigned kind=0;kind<4;++kind){auto bad=format(5);if(kind==0)bad.erase(bad.find("lfoExponential"));if(kind==1)bad+="extra";if(kind==2)bad.replace(bad.find("lfoExponential"),14,"wrong");if(kind==3)bad.replace(bad.find("-8388608"),8,"-8388609");auto before=v5;std::istringstream in(bad);check(!virion::ti2::loadEnvelopeTables(in,v5,&error)&&v5.lfoExponential==before.lfoExponential&&v5.attack==before.attack,"malformed v5 atomic rejection");}
 // Public output carrier is unipolar2B only for the qualified envelope.
 for(bool enabled:{false,true}){version5=enabled;auto p=patch(21,1,false);auto e=engine(p,48000.);e->noteOn(60,100);(void)render(*e,1,1);const auto value=e->presetLaneLfoValuesForAudit(0,0)[1];check(enabled?(value>=0.&&value<=2.):value<0.,"public envelope source domain");}
 // An alias is a distinct current source, not a mirror of the bipolar leg.
 {version5=true;auto a=patch(29,1,false);a.tiModulation.slots[0].destinations[0]=20;auto m=a;m.tiModulation.slots[0].source=22;auto alias=engine(a,48000.),main=engine(m,48000.);alias->noteOn(60,100);main->noteOn(60,100);const auto x=render(*alias,512,37),y=render(*main,512,37);check(x.finite&&y.finite&&std::memcmp(x.audio.data(),y.audio.data(),x.audio.size()*sizeof(virion::Stereo))!=0,"alias must not mirror main source");}
 // Retained public regression: both producers feed the SAME section receiver
 // in the same word units. These checks fail the old doubled LFO1 conversion
 // and the old unexpanded direct-route positive endpoint.
 for(int rawAmount:{0,64,127}){
  std::array<Output,6> outputs;
  for(unsigned lane=0;lane<2;++lane)for(unsigned route=0;route<3;++route){version5=true;auto p=patch(21,1,false);p.lfos[0]=p.lfos[1];p.tiModulation=virion::TIModulationSettings{};p.tiModulation.enabled=true;for(unsigned i=0;i<2;++i){p.tiModulation.lfos[i].envelope=true;p.tiModulation.lfos[i].contour=-20;}if(route==2){p.tiModulation.lfos[lane].destination=22;p.tiModulation.lfos[lane].amount=std::int8_t(rawAmount-64);}else{p.tiModulation.slots[0].source=std::uint8_t((route==1?29:21)+lane);p.tiModulation.slots[0].destinations[0]=22;p.tiModulation.slots[0].amounts[0]=std::int8_t(rawAmount-64);}auto e=engine(p,48000.);(void)render(*e,64,37);e->noteOn(60,100);outputs[3*lane+route]=render(*e,2048,37);check(outputs[3*lane+route].finite&&!outputs[3*lane+route].allocations,"receiver equivalence finite/alloc");}
  const auto equal=[&](unsigned a,unsigned b){return outputs[a].audio.size()==outputs[b].audio.size()&&std::memcmp(outputs[a].audio.data(),outputs[b].audio.data(),outputs[a].audio.size()*sizeof(virion::Stereo))==0;};
  check(equal(0,3),"LFO1/LFO2 direct main section22 units must agree");
  check(equal(2,5),"LFO1/LFO2 assigned main section22 units must agree");
  check(equal(0,2)&&equal(3,5),"direct/assigned section22 depth endpoints must agree");
  check(equal(1,4),"LFO1/LFO2 alias section22 units must agree");
 }
 unsigned cases=0;for(bool v5enabled:{false,true})for(unsigned lanes:{1u,4u})for(bool sync:{false,true})for(unsigned profile=21;profile<34;++profile){version5=v5enabled;auto p=patch(profile,lanes,sync);auto a=engine(p,48000.),b=engine(p,48000.);(void)render(*a,64,64);(void)render(*b,64,37);a->noteOn(60,100);b->noteOn(60,100);auto x=render(*a,2048,2048),y=render(*b,2048,37);check(x.finite&&y.finite&&!x.allocations&&!y.allocations,"finite allocation-free output");check(std::memcmp(x.audio.data(),y.audio.data(),x.audio.size()*sizeof(virion::Stereo))==0,"partition exact");check(clocks(*a,lanes)==clocks(*b,lanes),"clock partition exact");
 std::cout<<"{\"profile\":"<<profile<<",\"lanes\":"<<lanes<<",\"sync\":"<<sync<<",\"audio_hash\":"<<hashBytes(x.audio.data(),x.audio.size()*sizeof(virion::Stereo))<<",\"clocks_hash\":"<<clocks(*a,lanes)<<"}\n";
 for(unsigned step=0;step<3;++step){p.tiModulation.lfos[1].contour=step==0?-64:step==1?0:63;check(a->setPatch(p)&&b->setPatch(p),"held contour edit");auto u=render(*a,257,257),v=render(*b,257,37);check(u.finite&&v.finite&&!u.allocations&&!v.allocations&&std::memcmp(u.audio.data(),v.audio.data(),u.audio.size()*sizeof(virion::Stereo))==0,"held edit partitions");check(clocks(*a,lanes)==clocks(*b,lanes),"held clocks");}
 a->panic();a->prepare(48000.);check(a->activeVoices()==0,"reset clears voices");++cases;}
 check(cases==104,"declared104 authored public cells");std::cerr<<"PASS104 authored memoryonly publicEngine cells partitions held staticcontour reset clock allocation finite\n";return 0;}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
