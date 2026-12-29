#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>

namespace {
using namespace virion;
void check(bool ok,const char* message){if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}}
ti2::EnvelopeTables tables(){
    ti2::EnvelopeTables t;t.hasSustainSlope=true;t.attack.fill(16384);t.decay.fill(8192);
    for(unsigned i=0;i<33;++i)t.sustain[i]=std::int32_t(std::int64_t(i)*i*0x7fffff/1024);
    return t;
}
enum class NoiseModulation { arp, lfo1Assignable, lfo2Matrix };
std::vector<float> render(double amount,bool imported,bool envelopes,unsigned block,double rate,FilterRouting route,unsigned unison=1,bool held=false,bool originalMix=true,int8_t depth=0,NoiseModulation modulation=NoiseModulation::arp){
    auto e=std::make_unique<Engine>();
    ti2::OscillatorTables oscillator;oscillator.hasMix=true;
    oscillator.mixProfile={0x600000,0x600000,-0x200000,0x600000,-0x600000,0x200000};
    for(unsigned i=0;i<65;++i)oscillator.exponential[i]=0x400000+std::int32_t((std::int64_t(0x3fffff)*i)/64);
    oscillator.density.back()=oscillator.spread.back()=0x7fffff;
    check(e->setTI2OscillatorTables(oscillator),"synthetic source mix resource accepted");
    if(envelopes)check(e->setTI2EnvelopeTables(tables()),"synthetic gain resource accepted");
    Patch p;p.ti2OscillatorMix=originalMix;p.tiModulation.enabled=imported;p.ti2ClassicFilters=false;
    p.oscillatorSectionGain=0;p.noiseLevel=amount;p.gain=.01;p.unison=static_cast<UnisonCount>(unison);
    if(depth!=0){
        switch(modulation){
        case NoiseModulation::arp:
            p.tiModulation.slots[0]={28,{{23,0,0}},{{depth,0,0}}};
            break;
        case NoiseModulation::lfo1Assignable:
            p.lfos[0].waveform=LfoWave::square;p.lfos[0].rateHz=.01;
            p.tiModulation.lfos[0].destination=23;p.tiModulation.lfos[0].amount=depth;
            break;
        case NoiseModulation::lfo2Matrix:
            p.lfos[1].waveform=LfoWave::square;p.lfos[1].rateHz=.01;
            p.tiModulation.slots[0]={22,{{23,0,0}},{{depth,0,0}}};
            break;
        }
    }
    p.filterRouting=route;p.filter1Mode=p.filter2Mode=FilterMode::bypass;
    p.filterBalance=route==FilterRouting::split?.5:0.;
    p.amplitude={0,0,1,0};p.amplitudeVelocityAmount=0;p.unisonDetuneCents=0;
    check(e->setPatch(p),"noise fixture configures");e->prepare(rate);e->noteOn(69,100);
    constexpr unsigned frames=4096;std::vector<float> output(frames*2);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned at=0;at<frames;){
        if(held&&at==2048){p.noiseLevel=.71;check(e->setPatch(p),"held Noise Volume edit configures");}
        const unsigned boundary=held&&at<2048?2048u:frames;
        const unsigned n=std::min(block,boundary-at);e->render(output.data()+at,output.data()+frames+at,n);at+=n;
    }
    allocation_probe::trackAllocations=false;check(!allocation_probe::allocations,"noise rendering allocates nothing");
    for(float v:output)check(std::isfinite(v),"finite noise render");return output;
}
}
int main(){
    // The original oscillator resource adapter requires its native 48 kHz.
    // External rate conversion is a separate NativeOutputRate/SDK contract.
    for(double rate:{48000.})
        for(auto route:{FilterRouting::serial,FilterRouting::parallel,FilterRouting::split})
            for(unsigned count:{1u,4u})for(unsigned raw:{0u,11u,39u,71u,111u,127u}){
                const double amount=raw/127.;const auto expected=ti2::oscillatorAuxiliaryGain(tables(),amount);
                const auto actual=render(amount,true,true,256,rate,route,count);
                check(actual==render(expected,false,true,256,rate,route,count),"recovered Noise Volume equals existing shared curve at audio consumer");
                check(actual==render(amount,true,true,37,rate,route,count),"noise curve preserves callback partition");
                check(render(amount,true,true,256,rate,route,count,true)==render(amount,true,true,37,rate,route,count,true),"held Noise Volume edits preserve callback partition and gain preparation");
                check(render(amount,true,false,256,rate,route,count)==render(amount,false,false,256,rate,route,count),"missing envelope resources preserve linear fallback");
                check(render(amount,true,true,256,rate,route,count,false,false)==render(amount,false,true,256,rate,route,count,false,false),"native-authored original-mix flag OFF preserves linear fallback");
            }
    for(const int8_t depth:{-12,12}) {
        const auto route=FilterRouting::split;
        const auto modulated=render(64./127.,true,true,37,48000.,route,1,false,true,depth);
        const auto manual=render(double(64-depth)/127.,true,true,256,48000.,route);
        check(modulated==manual,"Noise Volume matrix amount uses original raw level steps");
    }
    for(auto modulation:{NoiseModulation::lfo1Assignable,NoiseModulation::lfo2Matrix}) {
        const auto route=FilterRouting::split;
        const auto full=render(0.,true,true,37,48000.,route,1,false,true,63,modulation);
        check(full==render(64./127.,true,true,256,48000.,route),"Noise Volume LFO full depth reaches raw 64");
        check(full!=render(63./127.,true,true,256,48000.,route),"Noise Volume LFO full depth is distinct from raw 63");
    }
    std::cout<<"PASS: Noise Volume shared curve at resource-native48k; Serial/Parallel/Split, Unison1/4, block partitions, missing-resource fallback and allocation checks\n";
}
