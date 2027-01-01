// Functional composition witness, not qualification of the original Word Graph.
#include <virion/effects.hpp>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <iostream>
#include "allocation_probe.hpp"
using namespace virion;
static unsigned checks=0;
static void check(bool ok,const char* message){++checks;if(!ok)throw std::runtime_error(message);}
static EffectsSettings settings(bool expanded,unsigned type,double mix){
    EffectsSettings s{};s.expanded=expanded;
    s.distortionMix=0;s.chorusType=0;s.chorusMix=0;s.delayMode=0;s.delayType=0;
    s.delayMix=0;s.reverbMode=0;s.reverbMix=0;s.phaserMix=0;
    s.eqLowGainDb=s.eqMidGainDb=s.eqHighGainDb=0;
    s.characterType=0;s.characterAmount=0;
    s.filterBankType=type;s.filterBankEnabled=true;s.filterBankMix=mix;
    s.filterBankFrequencyHz=713;s.filterBankShapeL=-.25;s.filterBankShapeR=.5;
    s.filterBankSlope=.35;s.filterBankResonanceQ=2;
    return s;
}
static void exactExpandedLegacy(double rate,double mix,bool modulation){
    auto legacy=std::make_unique<Effects>(),expanded=std::make_unique<Effects>();
    legacy->prepare(rate);expanded->prepare(rate);
    const auto module=Effects::tiLegacyModuleForMatrixDestination(78);
    legacy->setTILegacyModules(module);expanded->setTILegacyModules(module);
    auto a=settings(false,11,mix),b=settings(true,11,mix);
    legacy->setSettings(a,120,true,true);expanded->setSettings(b,120,true,true);
    unsigned processed=0;double tail=0;
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned i=0;i<2048;++i){
        if(i==257||i==513){
            a.filterBankFrequencyHz=b.filterBankFrequencyHz=i==257?1379:713;
            a.filterBankSlope=b.filterBankSlope=i==257?.65:.35;
            legacy->setSettings(a,120,true,true);expanded->setSettings(b,120,true,true);
        }
        if(i==769||i==897){a.filterBankEnabled=b.filterBankEnabled=i==897;legacy->setSettings(a,120,true,true);expanded->setSettings(b,120,true,true);}
        if(modulation&&(i==333||i==577||i==666)){
            std::array<double,128> offsets{};
            if(i!=666){offsets[96]=i==333?.05:-.03;offsets[78]=i==333?.1:-.02;offsets[81]=i==333?-.2:.3;}
            legacy->setTIMatrixModulation(offsets);expanded->setTIMatrixModulation(offsets);
        }
        if(i==1024){legacy->reset();expanded->reset();}
        const double input=i<1536?double(int(i%23)-11)/256.:0.;
        const Stereo v{input,double(int(i%17)-8)/512.*(i<1536)};
        const auto x=legacy->process(v),y=expanded->process(v);
        check(x.left==y.left&&x.right==y.right,"Expanded BP11 must compose the existing imported insert exactly");
        check(std::isfinite(y.left)&&std::isfinite(y.right),"nonfinite BP11 output");
        processed+=y.left!=v.left||y.right!=v.right;
        if(i>=1536)tail+=std::abs(y.left)+std::abs(y.right);
    }
    allocation_probe::trackAllocations=false;
    check(allocation_probe::allocations==0,"live BP11 processing or settings allocated");
    check(processed>100&&tail>0,"BP11 witness must process input and retain tail");
}
static void emit(double value){std::uint64_t bits=0;std::memcpy(&bits,&value,sizeof bits);std::printf("%llx ",static_cast<unsigned long long>(bits));}
static void compatibility(){
    // All paths outside imported nonresearch BP11 must remain bit-identical
    // to the baseline binary, including inactive/disabled and selector edits.
    for(unsigned role=0;role<8;++role){
        auto fx=std::make_unique<Effects>();fx->prepare(role==7?44100.:48000.);
        const bool imported=role!=0,research=role==1;
        fx->setTI2ResearchModels(research);
        auto s=settings(role!=2,role==3?9:role==4?10:role==5?1:11,.7);
        if(role==6)s.filterBankEnabled=false;
        if(role==7)s.filterBankType=0;
        fx->setSettings(s,120,true,imported);
        for(unsigned i=0;i<384;++i){
            if(i==63||i==127){s.filterBankFrequencyHz=i==63?1100:713;fx->setSettings(s,120,true,imported);}
            if(i==256)fx->reset();
            const auto y=fx->process({double(int(i%23)-11)/256.,double(int(i%17)-8)/512.});
            emit(y.left);emit(y.right);std::putchar('\n');
        }
    }
}
int main(int argc,char** argv){try{
    if(argc==2&&std::strcmp(argv[1],"--compat")==0){compatibility();return 0;}
    check(argc==1,"unexpected arguments");
    for(double rate:{44100.,48000.})for(double mix:{0.,.2,1.})for(bool modulation:{false,true})exactExpandedLegacy(rate,mix,modulation);
    std::cout<<"PASS existing BP11 composition checks="<<checks<<"\n";return 0;
}catch(const std::exception& e){allocation_probe::trackAllocations=false;std::cerr<<e.what()<<"\n";return 1;}}
