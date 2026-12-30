#include "virion/ti2_program_owners.hpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <iostream>
namespace c=virion::ti2::character;
void check(bool ok){if(!ok)std::abort();}
c::FixedCoefficientBank bank(unsigned rate) {
    c::FixedCoefficientBank b;b.sampleRate=rate;b.rateWord=1;
    for(unsigned i=0;i<b.selectors.size();++i){
        const auto topology=*c::fixedTopology(b.selectors[i]);
        for(unsigned s=0;s<topology.sections;++s){
            auto& row=b.profiles[i].sections[s];
            row=topology.chain[s]==c::Section::firstOrder?std::array<std::int32_t,5>{2097152,524288,1048576,0,0}:
                std::array<std::int32_t,5>{topology.chain[s]==c::Section::scaledBiquad?65536:2097152,32768,-16384,1048576,-524288};
        }
        b.profiles[i].gain=topology.postGain?4194304:0;
    }return b;
}
c::WordStereo input(unsigned i){return {{std::int32_t(i*7919u%1048576u)-524288,std::int32_t(i*1213u%524288u)-262144}};}
int main(){
 namespace o=virion::ti2::owners;
 o::Pool<2> pool;c::FixedRuntime fresh;fresh.prepare(48000);
 check(fresh.setResource(bank(48000))&&fresh.construct(6));
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 auto* a=pool.receive(0);check(a&&pool.constructed(*a,fresh,0,false));
 o::Pool<2>::Voice oldVoice,newVoice;check(pool.latch(oldVoice));
 check(a->words.state==0x50000&&a->words.voices==1);
 for(unsigned n=0;n<64;++n)check(a->character.process(input(n)).has_value());
 auto retained=a->character;
 auto* b=pool.receive(0);check(b&&a->words.state==0x40000);
 check(pool.constructed(*b,fresh,0,false)&&pool.latch(newVoice));
 check(oldVoice.owner==a&&newVoice.owner==b&&a->words.state==0x30000);
 for(unsigned n=64;n<128;++n)check(a->character.process(input(n))==retained.process(input(n)));
 o::Vector vector{};for(unsigned i=0;i<64;++i)vector[i]=input(i+128);
 auto expected=vector;for(auto& x:expected){auto y=retained.process(x);check(y.has_value());x=*y;}
 check(pool.characterVector(*a,vector,64,0,1)&&vector==expected);
 auto invalidVector=vector;invalidVector[3][1]=8388608;auto frozen=invalidVector;
 check(!pool.characterVector(*a,invalidVector,64,0,1)&&invalidVector==frozen);
 a->words.deadline=100;
 check(pool.serviceOwner(*a,0,0x7fffff)==o::Service::audio);
 check(!pool.retire(*a)&&pool.release(oldVoice));
 check(pool.serviceOwner(*a,0,0x7fffff)==o::Service::releaseStarted);
 check(a->words.state==0x20000&&a->words.deadline==0x89d&&pool.releaseOwners()==1);
 o::Vector silence{};a->words.commonEnabled=0;a->words.reload=100;a->words.activity=0;
 check(o::tail(a->words,silence,64,1,0x7fffff));
 for(unsigned i=0;i<500&&a->words.deadline;++i)check(o::tail(a->words,silence,64,1,0x7fffff));
 check(a->words.deadline==0&&pool.serviceOwner(*a,0,0x7fffff)==o::Service::retire);
 check(pool.retire(*a)&&pool.head()==b&&pool.releaseOwners()==0);
 check(pool.receive(0)==a);check(!pool.receive(0));
 o::Pool<2>::Voice blocked;check(!pool.latch(blocked));
 o::State bad;bad.activity=8388608;auto saved=silence;
 check(!o::tail(bad,silence,64,1,1)&&saved==silence);
 allocation_probe::trackAllocations=false;check(allocation_probe::allocations==0);
 std::cout<<"PASS old/new voice owner retention, independent histories, detector retirement, budget failure and zero allocation\n";
}
