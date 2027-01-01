#include "virion/ti2_lfo_saw_adapter.hpp"
#include "virion/engine.hpp"
#include <array>
#include <cassert>
#include <iostream>
#include <memory>
#include <sstream>
using namespace virion::ti2;
static std::string document(unsigned version){std::ostringstream s;s<<"VirionEnvelopeTables "<<version<<" "<<(version==1?33:37)<<"\nattack\n";for(unsigned i=0;i<33;++i)s<<"1 ";s<<"\ndecay\n";for(unsigned i=0;i<(version==1?33u:37u);++i)s<<"1 ";s<<"\nsustain\n";for(unsigned i=0;i<33;++i)s<<"0 ";s<<"\n";if(version>=3)s<<"velocityGuard 0\n";if(version>=4){s<<"lfoKeyfollow\n";for(unsigned i=0;i<25;++i)s<<i*32768u<<" ";s<<"\n";}if(version>=5){s<<"lfoExponential\n";for(unsigned i=0;i<110;++i)s<<"0 ";s<<"\n";}if(version>=6)s<<"lfoSawInverse\n0 0 0 0 0\n";return s.str();}
int main(){
 unsigned checks=0;
 for(unsigned version=1;version<=6;++version){EnvelopeTables t;std::istringstream in(document(version));assert(loadEnvelopeTables(in,t));assert(t.hasSustainSlope==(version>=2));assert(t.hasVelocityGuard==(version>=3));assert(t.hasLfoKeyfollow==(version>=4));assert(t.hasLfoExponential==(version>=5));assert(t.hasLfoSawInverse==(version>=6));for(auto n:t.attack)assert(n==1);for(auto n:t.decay)assert(n==1);for(auto n:t.sustain)assert(n==0);for(auto n:t.lfoSawInverse)assert(n==0);if(version<6)assert(!envelopeSawAtGivenPhase(t,0,64));++checks;}
 EnvelopeTables t;{std::istringstream in(document(6));assert(loadEnvelopeTables(in,t));}
 const auto original=t;
 constexpr std::array<int32_t,5> phases{{-8388608,-1,0,1,8388607}};
 constexpr std::array<int32_t,5> expectedB{{4194304,0,0,-1,-4194304}},expectedU{{8388607,4194304,4194304,4194303,0}};
 for(unsigned i=0;i<phases.size();++i){const auto v=envelopeSawAtGivenPhase(t,phases[i],64);assert(v&&v->bipolar==expectedB[i]&&v->unipolar==expectedU[i]);assert(v->bipolarAccumulator== -int64_t(phases[i])*8388608);++checks;}
 assert(t.attack==original.attack&&t.decay==original.decay&&t.sustain==original.sustain&&t.lfoExponential==original.lfoExponential&&t.lfoSawInverse==original.lfoSawInverse);++checks;
 assert(!envelopeSawAtGivenPhase(t,0,128)&&!envelopeSawAtGivenPhase(t,-8388609,64)&&!envelopeSawAtGivenPhase(t,8388608,64));checks+=3;
 auto missing=t;missing.hasLfoExponential=false;assert(!envelopeSawAtGivenPhase(missing,0,64));missing=t;missing.hasLfoSawInverse=false;assert(!envelopeSawAtGivenPhase(missing,0,64));checks+=2;
 for(const auto& bad:std::array<std::string,4>{{document(6)+"extra",document(6).substr(0,document(6).find("lfoSawInverse")),document(5)+"lfoSawInverse\n0 0 0 0 0\n","VirionEnvelopeTables 7 37\n"}}){auto destination=t;std::istringstream in(bad);assert(!loadEnvelopeTables(in,destination)&&destination.lfoSawInverse==t.lfoSawInverse&&destination.attack==t.attack);++checks;}
 {auto bad=document(6);const auto at=bad.find("lfoSawInverse\n")+14;bad.replace(at,1,"8388608");auto destination=t;std::istringstream in(bad);assert(!loadEnvelopeTables(in,destination)&&destination.lfoSawInverse==t.lfoSawInverse);++checks;}
 // Direct callers must satisfy the same resource contract as file readers.
 auto engine=std::make_unique<virion::Engine>(48000.);
 auto valid=t;valid.sustain.fill(0x400000);
 assert(engine->setTI2EnvelopeTables(valid));++checks;
 for(const auto word:{-8388608,8388607}){auto edge=valid;edge.lfoSawInverse[2]=word;assert(engine->setTI2EnvelopeTables(edge));++checks;}
 for(const auto word:{-8388609,8388608}){auto invalid=valid;invalid.lfoSawInverse[2]=word;assert(!engine->setTI2EnvelopeTables(invalid));++checks;}
 auto invalid=valid;invalid.hasLfoExponential=false;assert(!engine->setTI2EnvelopeTables(invalid));++checks;
 assert(engine->setTI2EnvelopeTables(valid));++checks;
 std::cout<<"PASS optional Saw V6 resource-free API/old-version/null/bounds/pure-value invariants checks="<<checks<<"\n";
}
