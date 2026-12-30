#include "virion/ti2_filterbank_xfade_resources.hpp"
#include "virion/ti2_filterbank_xfade_processor.hpp"
#include <cassert>
#include <sstream>
#include <string>
namespace fb=virion::ti2_filterbank;
int main() {
    fb::XFadeGraph graph;
    assert(!graph.step({0,0}));
    for(unsigned selector=0;selector<12;++selector) {
        fb::XFadeGraph candidate;
        const bool active=selector>=5&&selector<=8;
        assert(candidate.construct(selector,{0x400000,0,0,0,0})==active);
        if(!active)continue;
        for(auto sample:{-0x800000,-1,0,1,0x7fffff}) {
            const auto result=candidate.step({sample,-sample/2});
            assert(result&&(*result)[0]==sample&&(*result)[1]==-sample/2);
        }
        const auto history=candidate.histories();
        assert(!candidate.coefficients({0x800000,0,0,0,0}));
        assert(candidate.histories()[0][0].input1==history[0][0].input1);
        assert(candidate.coefficients({0,0,0,0,0}));
        assert(candidate.histories()[0][0].input1==history[0][0].input1);
        assert(!candidate.step({0x800000,0}));
        assert(candidate.construct(selector,{0x400000,0,0,0,0}));
        assert(candidate.histories()[0][0].input1==0);
    }
    assert(fb::xfadeNumerator({0,0,0},0,1));
    const auto wrapped=fb::xfadeNumerator({0,0x7fffff,0},0,0x7fffff);
    assert(wrapped&&wrapped->b0==-0x800000&&wrapped->b1==0&&wrapped->b2==0x7fffff);
    assert(!fb::xfadeNumerator({0x800000,0,0},0,0));
    assert(fb::xfadeNumerator({0,0,0},0,0));
    std::array<std::uint8_t,fb::xfadeControlResourceBytes> bytes{};
    constexpr std::array<unsigned,8> header{{0x54434656,1,117,65,34,3,3,0}};
    for(unsigned i=0;i<8;++i)for(unsigned b=0;b<4;++b)bytes[4*i+b]=std::uint8_t(header[i]>>(8*b));
    // Artificial positive constants; all synthetic lookup values stay zero.
    for(unsigned word:{1u,3u,4u,5u,6u,7u,8u})bytes[32+3*word]=1;
    const auto resource=fb::parseXFadeControlTables(bytes.data(),bytes.size());
    assert(resource&&resource->valid());
    for(unsigned count=0;count<bytes.size();++count)assert(!fb::parseXFadeControlTables(bytes.data(),count));
    assert(!fb::parseXFadeControlTables(nullptr,bytes.size()));
    auto damaged=bytes;damaged[4]=2;assert(!fb::parseXFadeControlTables(damaged.data(),damaged.size()));
    damaged=bytes;damaged[32+3*8]=0;assert(!fb::parseXFadeControlTables(damaged.data(),damaged.size()));
    const std::string data(reinterpret_cast<const char*>(bytes.data()),bytes.size());
    std::istringstream valid(data);assert(fb::loadXFadeControlTables(valid));
    std::istringstream extra(data+"x");assert(!fb::loadXFadeControlTables(extra));
    auto stored=*fb::storedControls({5,127,64,127,127,127,127});
    assert(fb::xfadeControls(stored,*resource));
    fb::BiquadDenominatorTables denominator;
    fb::CoefficientWrites produced{731,{}};
    assert(fb::XFadeProcessor::generate(stored,0,*resource,denominator,&produced)&&produced.shapeY34==resource->denominatorShape);
    stored.frequency=-1;assert(!fb::xfadeControls(stored,*resource));produced.shapeY34=731;
    assert(!fb::XFadeProcessor::generate(stored,0,*resource,denominator,&produced)&&produced.shapeY34==731);
}
