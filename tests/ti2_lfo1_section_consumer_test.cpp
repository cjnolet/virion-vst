#define VIRION_PRESET_FEATURE_AUDIT 1
#define VIRION_EFFECTS_TEST_COUNTERS 1
#include <virion/engine.hpp>
#include <virion/ti2_lfo_word_source.hpp>
#include <virion/ti2_matrix_target.hpp>
#include "allocation_probe.hpp"
#include <memory>
#include <vector>
#include <stdexcept>
#include <iostream>
namespace {
void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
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


std::unique_ptr<virion::Engine> make(bool routed){using namespace virion;auto e=std::make_unique<Engine>(48000.);check(e->setTI2OscillatorTables(authoredOscillators())&&e->setTI2EnvelopeTables(authoredEnvelopes())&&e->setSharedUnisonFilter(true),"authored current-profile resources");Patch p;p.oscillator1=Waveform::saw;p.oscillator2=Waveform::pulse;p.oscillatorMix=.35;p.gain=.1;p.amplitude={0,0,1,.01};p.amplitudeVelocityAmount=0;p.filter1Mode=p.filter2Mode=FilterMode::bypass;p.ti2OscillatorMix=true;p.tiModulation.enabled=true;p.effects.expanded=true;p.oscillatorSectionGain=80./64.;p.lfos[0].waveform=LfoWave::sampleHold;p.lfos[0].rateHz=40.;p.tiModulation.lfos[0].destination=22;p.tiModulation.lfos[0].amount=routed?63:0;
 // Keep the same LFO owner active in both engines via a zero-depth Matrix
 // leg. An unreferenced zero assigned amount may intentionally idle it.
 p.tiModulation.slots[0].source=21;p.tiModulation.slots[0].destinations[0]=3;p.tiModulation.slots[0].amounts[0]=0;check(e->setPatch(p),"assigned source patch admission");e->prepare(48000.);std::vector<Stereo> warm(16384);e->renderVoiceBank(warm.data(),warm.size());e->noteOn(60,100);return e;}
int sourceWord(double held){using namespace virion::ti2;const auto word=int(std::clamp(std::floor(held*8388608.),-8388608.,8388607.));lfo_words::State state;state.randomHistory=word;lfo_words::Descriptor descriptor;descriptor.waveform=0x4f549;lfo_words::SourceContext context{word};const auto value=lfo_words::dispatchWith<lfo_words::Resources>(state,descriptor,0,0,0,nullptr,&context);check(bool(value),"canonical given-word S&H dispatch");return int(dsp_lab::sign_extend(std::uint32_t(value->bipolar)&0xfffe00u,24));}
}
int main(){try{auto routed=make(true),staticLevel=make(false);const auto envelope=authoredEnvelopes();unsigned checked=0,nonneutral=0;double maxError=0,energy=0;const auto allocations=allocation_probe::allocations;allocation_probe::trackAllocations=true;
 for(unsigned frame=0;frame<8192;++frame){virion::Stereo actual{},baseline{};routed->renderVoiceBank(&actual,1);staticLevel->renderVoiceBank(&baseline,1);const auto held=routed->presetLaneLfoValuesForAudit(0,0)[0];check(held==staticLevel->presetLaneLfoValuesForAudit(0,0)[0],"source history unaffected by assigned amount");virion::ti2::MatrixTarget target(80*65536);const auto q=target.replaceSource(0,sourceWord(held),virion::ti2::matrixDepthWord(63));const double coefficient=virion::ti2::oscillatorSectionGainAtControl(envelope,q);
  for(unsigned channel=0;channel<2;++channel){const double a=channel?actual.right:actual.left,b=channel?baseline.right:baseline.left,expected=b*coefficient;const double error=std::abs(a-expected);check(std::isfinite(a)&&std::isfinite(expected),"finite canonical section consumer");maxError=std::max(maxError,error);check(error<=1e-12,"canonical assigned LFO1 S&H consumer law");energy+=b*b;}nonneutral+=coefficient<.99;++checked;
 }
 allocation_probe::trackAllocations=false;check(allocation_probe::allocations==allocations,"consumer rendering and canonical check allocate nothing");check(checked==8192&&nonneutral>1000&&energy>.001,"consumer law has audible nonneutral coverage");std::cout<<"PASS consumer_frames="<<checked<<" nonneutral="<<nonneutral<<" max_double_error="<<maxError<<" original_calls=0 generated_audio_files=0\n";return 0;}catch(const std::exception&e){allocation_probe::trackAllocations=false;std::cerr<<e.what()<<'\n';return 1;}}
