#define VIRION_PRESET_FEATURE_AUDIT 1
#define VIRION_EFFECTS_TEST_COUNTERS 1
#include <virion/engine.hpp>
#include <virion/ti2_equalizer_runtime.hpp>
#include <virion/ti2_filter_coefficient_owner.hpp>
#include <fstream>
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
virion::ti2::FilterTables authoredFilters(){
 virion::ti2::FilterTables t;for(auto& row:t.gain)row.fill(4194304);
 t.hasAnalog=t.hasParallelMix=t.hasHardVoiceSaturation=t.hasParallelShaper=t.hasSerialDigital=t.hasFullVoiceSaturation=true;
 t.exponential.fill(4194304);t.parallelProfile[0]=4194304;
 t.hardInputGain.fill(4194304);t.hardOutputGain.fill(4194304);t.shaperOutputGain.fill(4194304);t.digitalOutputGain.fill(4194304);
 for(unsigned i=0;i<t.hardCurve.size();++i)t.hardCurve[i]=(int(i)-256)*8192;
 for(unsigned i=0;i<t.shaperCurve.size();++i)t.shaperCurve[i]=(int(i)-64)*32768;
 for(unsigned curve=0;curve<t.softerCurve.size();++curve){t.softerOutputGain[curve].fill(4194304);for(unsigned i=0;i<t.softerCurve[curve].size();++i)t.softerCurve[curve][i]=(int(i)-256)*8192;}
 t.voiceSaturationBitGain.fill(131072);for(unsigned i=0;i<t.voiceSaturationRate.size();++i)t.voiceSaturationRate[i]=65536+int(i)*65536;
 t.voiceSaturationRateCompensation={4194304,0,4194304,0};return t;
}
int main(){try{
 auto e=std::make_unique<virion::Engine>(48000.);auto o=oscillators();auto w=waves();virion::ti2::EnvelopeTables env;env.hasSustainSlope=true;env.attack.fill(16384);env.decay.fill(8192);env.hasLfoExponential=true;env.lfoExponential.fill(128);const auto filters=authoredFilters();check(e->setTI2OscillatorTables(o)&&e->setTI2Waves(w)&&e->setTI2EnvelopeTables(env)&&e->setTI2FilterTables(filters),"actual resource admission");
 using virion::FilterMode;using virion::FilterRouting;
 struct Profile{FilterRouting route;FilterMode first,second;unsigned saturation;};
 const std::array<Profile,8> profiles{{{FilterRouting::serial6,FilterMode::bandpass,FilterMode::lowpass12,9},{FilterRouting::serial,FilterMode::lowpass12,FilterMode::lowpass12,0},{FilterRouting::serial,FilterMode::highpass12,FilterMode::highpass12,6},{FilterRouting::serial6,FilterMode::lowpass24,FilterMode::highpass12,9},{FilterRouting::parallel,FilterMode::bandpass,FilterMode::notch,13},{FilterRouting::split,FilterMode::notch,FilterMode::bandpass,0},{FilterRouting::parallel,FilterMode::lowpass12,FilterMode::highpass12,9},{FilterRouting::serial6,FilterMode::notch,FilterMode::lowpass12,13}}};
 const auto patch=[&](unsigned profile,unsigned receiver,int amount){auto x=profiles[profile];virion::Patch p;p.ti2OscillatorMix=p.tiModulation.enabled=true;p.lfos[1].waveform=virion::LfoWave::triangle;p.tiModulation.lfos[1].envelope=true;p.filterRouting=x.route;p.ti2Serial6=x.route==FilterRouting::serial6;p.filter1Mode=x.first;p.filter2Mode=x.second;p.filterSaturation=std::uint8_t(x.saturation);p.tiModulation.lfo2Depths[2+receiver]=std::int8_t(amount-64);return p;};
 unsigned EngineCases=0,wordCases=0,nonexact=0;int minimum=0,maximum=0;double maxOffsetError=0.;
 for(unsigned profile=0;profile<profiles.size();++profile)for(unsigned receiver=0;receiver<2;++receiver)for(int amount=0;amount<128;++amount){auto p=patch(profile,receiver,amount);check(e->setPatch(p),"positive classical filter patch admission");const int depth=virion::ti2::filterSignedOffset(amount*65536);
  for(int B:{0,1,511,512,513,4194303,4194304,8388096,8388607}){const auto before=allocation_probe::allocations;allocation_probe::trackAllocations=true;const auto offsets=e->presetTIMatrixForAudit({{0.,B/4194304.,0.}});allocation_probe::trackAllocations=false;check(allocation_probe::allocations==before,"fixed cutoff matrix control must not allocate");const double expectedOffset=(B/4194304.)*(depth/8388608.)*(80./127.);const double err=std::abs(offsets[24+receiver]-expectedOffset);maxOffsetError=std::max(maxOffsetError,err);check(offsets[25-receiver]==0.,"independent fixed cutoff receiver changed");++EngineCases;
   check(err<1e-15,"actual Engine fixed Triangle cutoff contribution has wrong nonlinear-depth/word units");
   for(int base:{0,1,32768,64*65536+333,65*65536,65*65536+65535,126*65536+32768,127*65536,8388607}){
    virion::ti2::filter_owner::Inputs original;original.globalYC=B;original.rateX484B7=-26908;original.partX14=original.partX15=base;original.partX1A=original.ownerY1A=depth;const int canonical=virion::ti2::filter_owner::cutoff(original,receiver!=0);
    // Literal native recovered-filter join with zero envelope/key/othermatrix
    // terms: Engine cutoffTarget rounds base +8*offset*cutoffWordPerOctave,
    // then calls this maintained native cutoff-coordinate consumer.
    constexpr double perOctave=127.*65536./10.;const int q=std::int32_t(std::llround(base+8.*offsets[24+receiver]*perOctave));const int observed=int(virion::ti2FilterCutoffCoordinate(q,48000.));const int residual=observed-canonical;minimum=std::min(minimum,residual);maximum=std::max(maximum,residual);nonexact+=residual!=0;++wordCases;
    check(residual>=-3&&residual<=3,"fixed-cutoff stage residual exceeds declared3LSB bound");
   }
  }
 }
 std::cout<<std::setprecision(17)<<"{\"kind\":\"summary\",\"Engine_cases\":"<<EngineCases<<",\"stage_words\":"<<wordCases<<",\"max_offset_error\":"<<maxOffsetError<<",\"stage_nonexact\":"<<nonexact<<",\"stage_min\":"<<minimum<<",\"stage_max\":"<<maximum<<"}\n";
 unsigned outside=0;for(unsigned guard=0;guard<9;++guard)for(unsigned receiver=0;receiver<2;++receiver)for(int amount=0;amount<128;++amount)for(int B:{0,4194304,8388607}){auto p=patch(0,receiver,amount);auto tables=env;double previousContour=0.;if(guard==0)tables.hasLfoExponential=false;if(guard==1)p.ti2OscillatorMix=false;if(guard==2)p.tiModulation.enabled=false;if(guard==3)p.tiModulation.lfos[1].envelope=false;if(guard==4)p.lfos[1].waveform=virion::LfoWave::sine;if(guard==5)p.filterSaturation=7;if(guard==6)p.filter1Mode=FilterMode::analog1;if(guard==7)previousContour=.125;if(guard==8){p.tiModulation.slots[0].source=19;p.tiModulation.slots[0].destinations[0]=std::uint8_t(54+receiver);p.tiModulation.slots[0].amounts[0]=16;}check(e->setTI2EnvelopeTables(tables)&&e->setPatch(p),"outside patch admission");const auto offsets=e->presetTIMatrixForAudit({{0.,B/4194304.,0.}},previousContour);const double depth=std::clamp((amount-64)/64.+(guard==8?.25:0.),-1.,1.);const double expected=guard==2?0.:(B/4194304.)*depth;check(offsets[24+receiver]==expected,"outside fixed Triangle profile must retain prior depth carrier");++outside;}
 check(EngineCases==18432&&wordCases==165888&&outside==6912,"declared fixed cutoff tensor");std::cerr<<"PASS8classicalprofiles Engine18432 stage165888 outside6912; givenrawbase/rate-26908 zeroenv/key joins only; noaudio/original\n";return 0;
}catch(const std::exception& x){std::cerr<<x.what()<<'\n';return 1;}}
