#include "virion/ti2_phaser_words.hpp"
#include <cassert>
#include <iostream>
#include <random>
namespace p = virion::ti2_phaser_words;
using I = std::int64_t;
// Independent 417 integer recipe in accumulator units (test oracle only).
static I floorq(I a, I b) { I q=a/b; return q-(a%b<0); }
static I rnd(I a, unsigned b) {
    const I unit=I{1}<<b, q=floorq(a,unit), r=a-q*unit;
    return (q+(r>unit/2 || (r==unit/2 && q%2!=0)))*unit;
}
static std::int32_t transfer(I a, unsigned b=23) {
    const auto q=floorq(a,I{1}<<b);
    return static_cast<std::int32_t>(q<-8388608 ? -8388608 : q>8388607 ? 8388607 : q);
}
using RawState=std::array<std::int32_t,24>;
static RawState raw(const p::ChannelState& s) {
    RawState r{};
    for (unsigned j=0;j<6;++j) {
        r[2*j]=s.sections[j].input1;r[2*j+1]=s.sections[j].input2;
        r[12+2*j]=s.sections[j].output1;r[13+2*j]=s.sections[j].output2;
    }
    return r;
}
static p::Vector oracle(const p::Vector& in,const std::array<p::Coefficients,6>& c,
                        unsigned count,int dry,int wet,int fb,RawState& s) {
    p::Vector out{};
    I a=floorq(rnd(I(in[0])*(I{1}<<22)+2*I(fb)*s[12+2*(count-1)],24),2);
    for (unsigned n=0;n<64;++n) {
        const auto latest=n%2, older=1-latest;
        auto v=transfer(a);
        for (unsigned j=0;j<count;++j) {
            const unsigned k=2*j;
            a=2*(I(c[j].b0)*v+I(c[j].b1)*s[k+latest]+I(c[j].b2)*s[k+older]
               +I(c[j].f1)*s[12+k+latest]+I(c[j].f2)*s[12+k+older]);
            const auto y=transfer(rnd(a,23));
            s[k+older]=v;s[12+k+older]=y;v=y;
        }
        out[n]=transfer(4*(I(dry)*in[n]+I(wet)*v));
        const auto next=n<63?in[n+1]:0;
        a=floorq(rnd(I(next)*(I{1}<<22)+2*I(fb)*v,23),2);
    }
    return out;
}
int main() {
    std::mt19937 rng(425);
    const std::array<int,12> edges{{-8388608,-8388607,-4194304,-3,-2,-1,0,1,2,3,4194304,8388607}};
    auto word=[&]() { return static_cast<int>(rng()%16777216)-8388608; };
    std::array<p::ChannelState,2> states{};
    std::array<RawState,2> expected{};
    unsigned vectors=0;
    for (unsigned test=0;test<2400;++test) {
        unsigned ch=test%2, count=1+(test/2)%6;
        auto& state=states[ch];auto& ref=expected[ch];
        if (test%37==0) {state.reset();ref={};}
        if (test<144) {
            for (auto& section:state.sections) section={word(),word(),word(),word()};
            ref=raw(state);
        }
        p::Vector in{},out{};
        for (unsigned n=0;n<64;++n) in[n]=test<144?edges[(n+test)%edges.size()]:word();
        std::array<p::Coefficients,6> c{};
        for (auto& co:c) co={word(),word(),word(),word(),word()};
        const int dry=test<144?edges[test%12]:word();
        const int wet=test<144?edges[(test/12)%12]:word(), fb=word();
        auto exp=oracle(in,c,count,dry,wet,fb,ref);
        auto scalarState=state;
        p::Vector scalar{};
        for (unsigned n=0;n<64;++n)
            scalar[n]=p::step(in[n],n==0,c,count,dry,wet,fb,scalarState);
        assert(scalar==exp);assert(raw(scalarState)==ref);
        if (test%2) {out=in;p::process(out,out,c,count,dry,wet,fb,state);}
        else p::process(in,out,c,count,dry,wet,fb,state);
        assert(out==exp);assert(raw(state)==ref);++vectors;
    }
    // Tie witnesses distinguish the initial R24 from subsequent R23/halve.
    for (const int x : {-6,-2,2,6}) {
        p::Vector in{};in.fill(x);p::Vector out{};p::ChannelState state{};RawState ref{};
        std::array<p::Coefficients,6> c{};c[0].b0=4194304;
        const auto exp=oracle(in,c,1,0,2097152,0,ref);
        p::process(in,out,c,1,0,2097152,0,state);
        assert(out==exp);assert(raw(state)==ref);
        if (x==6 || x==-2) assert(out[0]!=out[1]);
        ++vectors;
    }
    std::array<p::HighpassState,2> hp{};
    std::array<std::array<int,2>,2> href{};
    for (unsigned test=0;test<600;++test) {
        const auto ch=test%2;
        p::Vector in{},expectedHP{};for (auto& x:in)x=word();expectedHP=in;
        p::HighpassCoefficients c{word(),word(),word()};
        const auto feedback=test%3==0?-1:test%3==1?0:1;
        if (test%31==0) {hp[ch].reset();href[ch]={};}
        if (feedback>0) for (auto& x:expectedHP) {
            auto y=transfer(2*(I(c.b0)*x+I(c.b1)*href[ch][0]+I(c.feedback)*href[ch][1]));
            href[ch]={x,y};x=y;
        }
        p::highpass(in,feedback,c,hp[ch]);assert(in==expectedHP);
        assert(hp[ch].previousInput==href[ch][0]);assert(hp[ch].previousOutput==href[ch][1]);
    }
    std::cout << vectors << " vector outputs/states and 600 HP guard/state cases exact\n";
}
