#include "virion/effects.hpp"
#include "allocation_probe.hpp"
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>

namespace {
using namespace virion;
void check(bool value,const char* message) {
    if(!value){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
struct Case {
    double rate=48000,bandwidth=20;
    unsigned mode=1,family=0;
    bool imported=true,route=true,research=false,expanded=false,modulate=false,reset=false;
};
std::vector<double> render(const Case& c) {
    auto fx=std::make_unique<Effects>();
    fx->prepare(c.rate);
    if(c.research)fx->setTI2ResearchModels(true);
    fx->setTILegacyModules(c.route?Effects::tiLegacyModuleForSoftDestination(84):0);
    EffectsSettings s;
    s.expanded=c.expanded;
    s.chorusMix=s.reverbMix=s.distortionMix=s.phaserMix=0;
    s.delayMode=std::uint8_t(c.mode);s.delayType=std::uint8_t(c.family);
    s.delaySeconds=.02;s.delaySync=false;s.delayMix=.75;s.delayFeedback=.3;
    s.delayModDepthMs=0;s.delayColor=0;s.delayBandwidthHz=c.bandwidth;
    fx->setSettings(s,120,true,c.imported);
    constexpr unsigned frames=32768;
    std::vector<double> output(frames*2);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned pass=0;pass<(c.reset?2u:1u);++pass) {
        if(pass)fx->reset();
        for(unsigned i=0;i<frames;++i) {
            if(c.modulate && i%64==0) {
                std::array<double,128> offsets{};
                offsets[70]=i<2048?.015:0;offsets[71]=i<4096?.01:0;
                fx->setTIMatrixModulation(offsets);
            }
            const double input=i<256?.01*std::sin(2*pi*997*i/c.rate):0;
            const auto value=fx->process({input,.5*input});
            check(std::isfinite(value.left)&&std::isfinite(value.right),"finite routed delay output");
            output[2*i]=value.left;output[2*i+1]=value.right;
        }
    }
    allocation_probe::trackAllocations=false;
    check(!allocation_probe::allocations,"routed delay processing/modulation/reset allocate nothing");
    return output;
}
bool bandwidthNull(Case c) {
    c.bandwidth=20;const auto a=render(c);c.bandwidth=18000;return a==render(c);
}
}
int main() {
    for(double rate:{44100.,48000.,96000.})for(unsigned mode:{1u,2u,3u,4u,5u,6u,10u,15u,22u}) {
        Case c;c.rate=rate;c.mode=mode;
        check(bandwidthNull(c),"Tape bandwidth must not affect imported selectively routed Classic delay");
        c.modulate=true;
        check(bandwidthNull(c),"selective time/feedback modulation cannot enable Tape bandwidth in Classic");
        c.reset=true;
        check(bandwidthNull(c),"Classic bandwidth null survives reset and modulated reuse");
        c=Case{};c.rate=rate;c.mode=mode;c.route=false;
        check(bandwidthNull(c),"ordinary imported Classic bandwidth null remains exact");
    }
    Case c;c.family=1;
    check(!bandwidthNull(c),"selectively routed Tape retains its bandwidth processor");
    c=Case{};c.imported=false;
    check(!bandwidthNull(c),"native-authored routed effect retains existing bandwidth semantics");
    c=Case{};c.expanded=true;
    check(bandwidthNull(c),"expanded imported Classic delay ignores the Tape bandwidth control");
    c.imported=false;
    check(!bandwidthNull(c),"expanded native-authored delay retains its bandwidth control");
    c=Case{};c.research=true;
    check(!bandwidthNull(c),"experimental topology retains its existing bandwidth semantics");
    std::cout<<"PASS: imported selective Classic bandwidth nulls; rates, modulation, reset, allocations and Tape/native-authored/research exclusions\n";
}
