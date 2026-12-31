#include "virion/ti2_character_graph.hpp"
#include "allocation_probe.hpp"
#include <array>
#include <cstdlib>
#include <iostream>
namespace c=virion::ti2::character;
namespace {
void check(bool ok){if(!ok)std::abort();}
c::CoefficientRows coefficients(unsigned selector) {
    c::CoefficientRows rows{};const auto plan=*c::fixedTopology(selector);
    for(unsigned stage=0;stage<plan.sections;++stage) {
        if(plan.chain[stage]==c::Section::firstOrder)rows[stage]={2097152,524288,1048576,0,0};
        else rows[stage]={plan.chain[stage]==c::Section::scaledBiquad?65536:2097152,32768,-16384,1048576,-524288};
    }
    return rows;
}
c::WordStereo input(unsigned i){return {{std::int32_t(i*7919u%1048576u)-524288,std::int32_t(i*1213u%524288u)-262144}};}
}
int main() {
    // A long TI vector wraps its ADD accumulator even with valid24bit targets.
    c::GainHistory wrapHistory{-1};c::GainVector wrapGain;
    check(wrapGain.begin(-8388608,wrapHistory,512,0,false));
    for(unsigned i=0;i<512;++i){const auto sample=wrapGain.step(1000);check(bool(sample));if(i==256)check(*sample==-1000);if(i==257)check(*sample==1000);}
    // Exact original constructor sentinel: first gain vector uses its target,
    // later target changes start at the preceding target rather than restarting.
    c::GainHistory history;c::GainVector gain;
    check(gain.begin(4194304,history,4,2));
    for(unsigned i=0;i<4;++i)check(gain.step(1048576)==524288);
    check(gain.begin(2097152,history,4,2));
    constexpr std::array<std::int32_t,4> falling{{524288,458752,393216,327680}};
    for(auto value:falling)check(gain.step(1048576)==value);
    check(!gain.step(1048576));
    check(gain.begin(2097152,history,4,2));
    for(unsigned i=0;i<4;++i)check(gain.step(1048576)==262144);
    check(history.previousTarget==2097152);
    history.previousTarget=0x7ffff0;
    check(gain.begin(0x7fffff,history,2,1,true));
    check(gain.step(-8388608)==-8388608 && gain.step(8388607)==8388607);
    const auto previous=history.previousTarget;
    check(!gain.begin(8388608,history,2,1) && history.previousTarget==previous);

    unsigned nonzero=0;
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned selector:{1u,2u,4u,5u,6u}) {
        c::FixedGraph graph;
        auto rows=coefficients(selector);
        check(!graph.step({{1,2}}));check(!graph.beginVector(64,4));
        check(!graph.construct(3,rows));
        check(graph.construct(selector,rows,4194304));
        for(const auto& stage:graph.histories())for(const auto& channel:stage)
            check(!channel.history.input1&&!channel.history.input2&&!channel.history.output1&&!channel.history.output2&&!channel.previousB1&&!channel.previousB2);
        check(graph.gainHistories()[0].previousTarget==-8388608 && graph.gainHistories()[1].previousTarget==-8388608);
        check(!graph.beginVector(1,0)&&!graph.beginVector(3,0)&&!graph.beginVector(256,8)&&!graph.beginVector(64,9));
        check(graph.beginVector(64,4));
        for(unsigned i=0;i<37;++i){auto output=graph.step(input(i));check(bool(output));nonzero+=(*output)[0]!=0;}
        // An actual mid-vector value copy forks all filter/coefficient/gain
        // histories AND the vector-edge position. Rejected mutation must not
        // disturb either stream or commit a different coefficient target.
        auto fork=graph;
        check(!graph.construct(2,rows)&&!graph.coefficients(rows,0)&&!graph.beginVector(2,0));
        check(!graph.step({{8388608,0}}));check(graph.vectorIndex()==37);
        for(unsigned i=37;i<64;++i)check(graph.step(input(i))==fork.step(input(i)));
        check(!graph.active() && !fork.active() && !graph.step({{1,2}}));
        for(unsigned stage=0;stage<3;++stage)rows[stage][1]+=33;
        check(graph.coefficients(rows,2097152)&&fork.coefficients(rows,2097152));
        check(graph.beginVector(16,2)&&fork.beginVector(16,2));
        for(unsigned i=0;i<16;++i)check(graph.step(input(i+64))==fork.step(input(i+64)));
        auto invalid=rows;invalid[0][0]=8388608;
        check(!graph.coefficients(invalid,0)&&!graph.construct(selector,invalid,0));
        // A subsequent explicit original construction, unlike a coefficient
        // replacement, clears histories and restores the gain-node sentinel.
        check(graph.construct(selector,rows,4194304));
        for(const auto& stage:graph.histories())for(const auto& channel:stage)
            check(!channel.history.input1&&!channel.history.input2&&!channel.history.output1&&!channel.history.output2&&!channel.previousB1&&!channel.previousB2);
        check(graph.gainHistories()[0].previousTarget==-8388608);
    }
    allocation_probe::trackAllocations=false;
    check(nonzero>0&&allocation_probe::allocations==0);
    std::cout<<"PASS: original fixed-Character graph construction, persistent histories, gain lifecycle, vector-copy continuation, guarded updates and zero allocations\n";
}
