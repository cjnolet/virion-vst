#include "virion/engine.hpp"
#include "virion/preset_io.hpp"
#include "allocation_probe.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <vector>

namespace {
void check(bool value,const char* message){if(!value){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}}
virion::Patch patch(unsigned source,unsigned amount,unsigned destination) {
    virion::Patch p;p.oscillator1=p.oscillator2=virion::Waveform::sine;p.oscillatorMix=1.;
    p.oscillator1Semitones=-12;p.oscillator2Semitones=0;p.detuneCents=0;
    p.filter1Mode=p.filter2Mode=virion::FilterMode::bypass;p.amplitude={0,0,1,0};
    p.amplitudeVelocityAmount=0;p.gain=.01;p.unisonPhaseSpread=0;p.unisonDetuneCents=0;
    p.ti2ClassicFilters=false;p.tiModulation.enabled=true;
    p.tiModulation.classicFmSource=std::uint8_t(source);p.tiModulation.classicFmAmount=std::uint8_t(amount);
    p.tiModulation.lfos[1].destination=std::uint8_t(destination);p.tiModulation.lfos[1].amount=0;
    return p;
}
std::vector<float> render(virion::Patch p,unsigned block,double rate,bool held=false) {
    auto e=std::make_unique<virion::Engine>();check(e->setPatch(p),"static FM fixture configures");e->prepare(rate);e->noteOn(69,100);
    constexpr unsigned frames=4096;std::vector<float> out(frames*2);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned at=0;at<frames;) {
        if(held&&at==2048){p.tiModulation.classicFmAmount=83;check(e->setPatch(p),"held FM amount edit configures");}
        const auto boundary=held&&at<2048?2048u:frames;const auto count=std::min(block,boundary-at);
        e->render(out.data()+at,out.data()+frames+at,count);at+=count;
    }
    allocation_probe::trackAllocations=false;check(!allocation_probe::allocations,"static FM render/edit does not allocate");
    for(auto v:out)check(std::isfinite(v),"finite FM output");return out;
}
}
int main() {
    for(double rate:{44100.,48000.,96000.})for(unsigned source=0;source<4;++source)for(unsigned amount:{19u,83u,127u}) {
        auto p=patch(source,amount,0);const auto plain=render(p,256,rate);p.tiModulation.lfos[1].destination=16;
        const auto assigned=render(p,256,rate);check(plain==assigned,"zero-depth assignment cannot enable static classic FM");
        check(plain==render(p,37,rate),"static FM output independent of callback partition");
        p.tiModulation.lfos[1].destination=0;p.tiModulation.classicFmAmount=0;const auto off=render(p,256,rate);
        check(off!=plain,"static classic FM has an audible effect without a modulation assignment");
        p.tiModulation.lfos[1].destination=16;check(off==render(p,256,rate),"FM0 zero-depth assignment remains a null");
        auto moving=patch(source,0,0);const auto edit=render(moving,256,rate,true);moving.tiModulation.lfos[1].destination=16;
        check(edit==render(moving,37,rate,true),"held static FM edits agree with assigned zero-depth path");
    }
    auto p=patch(2,83,0);std::ostringstream text;check(virion::savePreset(text,p),"FM controls save");virion::Patch loaded;std::istringstream input(text.str());check(virion::loadPreset(input,loaded),"FM controls load");
    check(render(p,256,48000)==render(loaded,37,48000),"FM controls roundtrip to exact audio");
    for(unsigned source=4;source<7;++source) {
        auto x=patch(source,83,0),off=x;off.tiModulation.classicFmAmount=0;
        check(render(x,256,48000)==render(off,256,48000),"unsupported external FM sources keep their existing null");
    }
    auto native=patch(0,83,0),nativeOff=native;native.tiModulation.enabled=nativeOff.tiModulation.enabled=false;nativeOff.tiModulation.classicFmAmount=0;
    check(render(native,256,48000)==render(nativeOff,256,48000),"native-authored metadata with TI modulation disabled remains a null");
    std::cout<<"PASS: static classic FM, zero-depth assignment nulls, held edits, rates/partitions, state and allocation checks; external/native exclusions; coupled actual-resource scope separate\n";
}
