#define VIRION_EFFECTS_TEST_COUNTERS 1
#include "virion/effects.hpp"
#include "allocation_probe.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>

namespace {
using namespace virion;
void check(bool ok,const char* message){if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}}
struct Case {
    unsigned kind=11;
    double rate=48000,mix=0;
    bool imported=true,route=false,expanded=false,research=false,movingMix=false;
};
EffectsSettings settings(const Case& c) {
    EffectsSettings s;s.expanded=c.expanded;
    s.chorusMix=s.delayMix=s.reverbMix=s.distortionMix=s.phaserMix=0;
    s.filterBankType=std::uint8_t(c.kind);s.filterBankMix=c.mix;
    s.filterBankFrequencyHz=700;s.frequencyShiftHz=321;s.combNote=57;
    s.filterBankShapeL=s.filterBankShapeR=-.2;s.filterBankSlope=.4;s.filterBankResonanceQ=.7;
    return s;
}
std::vector<double> render(Case c) {
    auto fx=std::make_unique<Effects>();fx->prepare(c.rate);
    if(c.research)fx->setTI2ResearchModels(true);
    fx->setTILegacyModules(c.route?Effects::tiLegacyModuleForMatrixDestination(96):0);
    auto s=settings(c);fx->setSettings(s,120,true,c.imported);
    constexpr unsigned frames=8192;std::vector<double> output(frames*2);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned i=0;i<frames;++i) {
        if(c.movingMix && (i==2048 || i==4096)){s.filterBankMix=i==2048?1:.5;fx->setSettings(s,120,true,c.imported);}
        const double v=.01*std::sin(2*pi*997*i/c.rate);
        const auto y=fx->process({v,.5*v});
        check(std::isfinite(y.left)&&std::isfinite(y.right),"finite FilterBank output");
        output[2*i]=y.left;output[2*i+1]=y.right;
    }
    allocation_probe::trackAllocations=false;
    check(!allocation_probe::allocations,"FilterBank rendering and control edits allocate nothing");
    const auto count=fx->wetWorkCounts()[unsigned(EffectModule::filterBank)];
    const bool called=c.expanded||c.research||c.route||c.imported;
    const bool active=called&&c.kind&&((c.imported&&!c.expanded&&!c.research&&c.kind>=5)||c.mix>0);
    check((count>0)==active,"actual wet work follows imported/static versus optional-profile admission");
    return output;
}
}
int main() {
    for(double rate:{44100.,48000.,96000.})for(unsigned kind=1;kind<=11;++kind) {
        Case c;c.rate=rate;c.kind=kind;
        const auto zero=render(c);c.mix=1;const auto wet=render(c);
        if(kind>=5){check(zero==wet,"imported series filters ignore Mix endpoints");c.mix=.5;check(zero==render(c),"imported series filter midpoint remains an exact null");c.mix=0;c.movingMix=true;check(zero==render(c),"held Mix edits cannot reset or alter inserted filter state");}
        else check(zero!=wet,"imported effect families retain audible wet/dry Mix");
        c=Case{};c.rate=rate;c.kind=kind;c.mix=1;
        const auto staticWet=render(c);c.route=true;
        check(staticWet==render(c),"neutral FilterBank assignment does not enable an omitted static processor");
    }
    for(bool expanded:{false,true})for(bool research:{false,true}) {
        Case c;c.imported=false;c.expanded=expanded;c.research=research;c.route=true;
        const auto zero=render(c);c.mix=1;
        check(zero!=render(c),"native/Expanded/research retain their existing wet/dry series behavior");
    }
    auto fx=std::make_unique<Effects>();fx->prepare(48000);Case c;auto s=settings(c);
    fx->setSettings(s,120,true,true);
    for(unsigned i=0;i<2048;++i)fx->process({.01,-.02});
    s.filterBankEnabled=false;fx->setSettings(s,120,true,true);const auto before=fx->wetWorkCounts();
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned i=0;i<2048;++i){const auto y=fx->process({.01,-.02});check(y.left==.01&&y.right==-.02,"explicit FilterBank bypass stays dry");}
    check(before==fx->wetWorkCounts(),"bypassed FilterBank does no wet work");
    s.filterBankEnabled=true;fx->setSettings(s,120,true,true);
    for(unsigned i=0;i<2048;++i){const auto y=fx->process({0,0});check(y.left==0&&y.right==0,"FilterBank re-enable does not resurrect old state");}
    allocation_probe::trackAllocations=false;
    check(!allocation_probe::allocations,"FilterBank bypass/reset transition allocates nothing");
    std::cout<<"PASS: static imported FilterBank admission, series versus wet/dry Mix, held edits, neutral assignments, rates, allocation, bypass and optional-profile exclusions\n";
}
