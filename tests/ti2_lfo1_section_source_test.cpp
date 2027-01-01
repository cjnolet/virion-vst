#define VIRION_EFFECTS_TEST_COUNTERS 1
#define VIRION_PRESET_FEATURE_AUDIT 1
// Authored resource-free LFO1 S&H section-source lifecycle regression.
#include <virion/engine.hpp>
#include <virion/ti2_lfo1_section_source.hpp>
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
virion::Patch patch(unsigned profile,unsigned lanes,bool sync){using namespace virion;Patch p;
 p.oscillator1=Waveform::saw;p.oscillator2=Waveform::pulse;p.oscillatorMix=.35;p.gain=.1;
 p.ti2OscillatorMix=true;p.tiModulation.enabled=true;p.effects.expanded=true;
 p.oscillatorSectionGain=80./64.;p.amplitude={0,0,1,.01};p.amplitudeVelocityAmount=0;
 p.filter1Mode=p.filter2Mode=FilterMode::bypass;p.unison=static_cast<UnisonCount>(lanes);
 p.lfos[0].waveform=LfoWave::sampleHold;p.lfos[0].rateHz=40.;p.lfos[0].tempoSync=sync;p.lfos[0].beatsPerCycle=.0625;
 auto& l=p.tiModulation.lfos[0];l.destination=22;l.amount=63;
 switch(profile){
 case 1:l.amount=-64;break;
 case 2:l.amount=0;p.tiModulation.slots[0].source=24;p.tiModulation.slots[0].destinations[0]=100;p.tiModulation.slots[0].amounts[0]=16;break;
 case 3:l.amount=0;break;
 case 4:l.destination=0;break;
 case 5:l.destination=20;break;
 case 6:p.lfos[0].waveform=LfoWave::triangle;break;
 case 7:l.destination=0;p.lfos[1]=p.lfos[0];p.tiModulation.lfos[1].destination=22;p.tiModulation.lfos[1].amount=63;break;
 case 8:l.envelope=true;break;
 case 9:l.contour=1;break;
 case 10:p.tiModulation.slots[0].source=24;p.tiModulation.slots[0].destinations[0]=44;p.tiModulation.slots[0].amounts[0]=16;break;
 case 11:p.ti2OscillatorMix=false;break;
 case 12:l.fade=1;break;
 default:break;
 }return p;
}
std::unique_ptr<virion::Engine> engine(const virion::Patch& p,double rate){auto e=std::make_unique<virion::Engine>(rate);auto o=authoredOscillators();auto v=authoredEnvelopes();check(e->setTI2OscillatorTables(o)&&e->setTI2EnvelopeTables(v)&&e->setSharedUnisonFilter(true)&&e->setPatch(p),"authored resources and patch bind");e->prepare(rate);e->setTempo(120.);return e;}
Output render(virion::Engine&e,unsigned frames,unsigned block){Output out;out.audio.resize(frames);auto before=allocation_probe::allocations;allocation_probe::trackAllocations=true;for(unsigned at=0;at<frames;at+=block)e.renderVoiceBank(out.audio.data()+at,std::min(block,frames-at));allocation_probe::trackAllocations=false;out.allocations=allocation_probe::allocations-before;for(const auto& v:out.audio)out.finite&=std::isfinite(v.left)&&std::isfinite(v.right);return out;}
std::uint64_t clocks(const virion::Engine&e,unsigned lanes){std::vector<double> values;values.push_back(e.activeVoices());for(unsigned lane=0;lane<lanes;++lane){const auto l=e.presetLaneLfoValuesForAudit(0,lane);for(unsigned i=0;i<3;++i){values.push_back(l[i]);values.push_back(e.presetLaneLfoPhaseForAudit(0,lane,i));}}return hashBytes(values.data(),values.size()*sizeof(double));}
}
int main(){try{
 // The actual TI2 oscillator-resource API is 48k only. Check rejection
 // explicitly instead of constructing an unsupported mixed-rate fixture.
 {auto unsupported=std::make_unique<virion::Engine>(44100.);check(!unsupported->setTI2OscillatorTables(authoredOscillators()),"44.1k resource install rejects");auto loaded=std::make_unique<virion::Engine>(48000.);check(loaded->setTI2OscillatorTables(authoredOscillators()),"48k resource installs");bool rejected=false;try{loaded->prepare(44100.);}catch(const std::invalid_argument&){rejected=true;}check(rejected&&loaded->sampleRate()==48000.,"unsupported resource rate fails atomically");}
 unsigned cases=0;for(double rate:{48000.})for(unsigned lanes:{1u,4u})for(bool sync:{false,true})for(unsigned profile=0;profile<13;++profile){auto p=patch(profile,lanes,sync);auto a=engine(p,rate),b=engine(p,rate);(void)render(*a,64,64);(void)render(*b,64,37);a->noteOn(60,100);b->noteOn(60,100);auto x=render(*a,8192,8192),y=render(*b,8192,37);check(x.finite&&y.finite&&!x.allocations&&!y.allocations,"finite allocation-free public Engine output");check(x.audio.size()==y.audio.size()&&std::memcmp(x.audio.data(),y.audio.data(),x.audio.size()*sizeof(virion::Stereo))==0,"public Engine callback partition exact");check(clocks(*a,lanes)==clocks(*b,lanes),"public LFO clocks and values partition exact");
 std::cout<<"{\"profile\":"<<profile<<",\"rate\":"<<rate<<",\"lanes\":"<<lanes<<",\"sync\":"<<sync<<",\"audio_hash\":"<<hashBytes(x.audio.data(),x.audio.size()*sizeof(virion::Stereo))<<",\"clocks_hash\":"<<clocks(*a,lanes)<<"}\n";
 // Held edits and reset use the public state-update path; no source/clock reset
 // is introduced by the pure source-word adapter.
 for(unsigned step=0;step<4;++step){p.tiModulation.lfos[0].amount=step==0?0:step==1?-17:63;p.lfos[0].waveform=step==2?virion::LfoWave::sine:virion::LfoWave::sampleHold;check(a->setPatch(p)&&b->setPatch(p),"held source edit binds");auto u=render(*a,257,257),v=render(*b,257,37);check(u.finite&&v.finite&&!u.allocations&&!v.allocations&&std::memcmp(u.audio.data(),v.audio.data(),u.audio.size()*sizeof(virion::Stereo))==0,"held source/null/mode/depth edits partition exact");check(clocks(*a,lanes)==clocks(*b,lanes),"held source edits retain public clocks");}
 a->panic();a->prepare(rate);check(a->activeVoices()==0,"reset does not retain source voices");++cases;}
 check(cases==52,"full public Engine profile count");std::cerr<<"PASS52publicEngineprofiles_partitions_held_depth_mode_null_clock_alloc_reset\n";return 0;}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
