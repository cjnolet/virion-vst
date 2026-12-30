#include "virion/ti2_character_kernels.hpp"
#include "allocation_probe.hpp"
#include <array>
#include <cstdlib>
#include <iostream>
namespace c=virion::ti2::character;
void check(bool ok){if(!ok)std::abort();}
int main() {
    const c::BiquadCoefficients coefficients{65536,32768,-16384,1048576,-524288};
    c::ScaledBiquadState continuous,split;
    std::array<std::int32_t,64> a{},b{};
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned vector=0;vector<17;++vector) {
        auto current=coefficients;
        current.b1+=int(vector)*127;current.b2-=int(vector)*53;
        for(unsigned i=0;i<64;++i)a[i]=c::scaledBiquad(int((vector*64+i)*7919%1048576)-524288,current,continuous,i,64);
        for(unsigned start:{0u,37u})for(unsigned i=start;i<(start==0?37u:64u);++i)
            b[i]=c::scaledBiquad(int((vector*64+i)*7919%1048576)-524288,current,split,i,64);
        check(a==b);
        check(continuous.previousB1==current.b1 && continuous.previousB2==current.b2);
        check(continuous.history.input1==split.history.input1 && continuous.history.input2==split.history.input2 && continuous.history.output1==split.history.output1 && continuous.history.output2==split.history.output2);
    }
    c::FirstOrderState one; c::BiquadState two;
    for(unsigned i=0;i<64;++i){check(c::firstOrder(0,{2097152,0,2097152},one)==0);check(c::biquad(0,{},two)==0);}
    allocation_probe::trackAllocations=false;check(allocation_probe::allocations==0);
    continuous.reset();continuous.reset();
    check(!continuous.previousB1&&!continuous.previousB2&&!continuous.history.input1&&!continuous.history.input2&&!continuous.history.output1&&!continuous.history.output2);
    const c::BiquadCoefficients tie{65536,0,0,0,0};
    // The vector's initial/final nearest-even transfers differ from its interior floor.
    std::array<std::int32_t,4> actual{};
    for(unsigned i=0;i<4;++i)actual[i]=c::scaledBiquad(-1,tie,continuous,i,4);
    check((actual==std::array<std::int32_t,4>{{0,-1,-1,0}}));
    std::cout<<"PASS: original Character word adapters, vector boundaries, coefficient history, callback splits, reset and zero allocations\n";
}
