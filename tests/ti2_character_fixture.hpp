#pragma once
#include "virion/ti2_character_resource.hpp"
#include <cassert>

namespace virion::test {
// Public format/routing fixtures, not firmware coefficients or runtime state.
inline ti2::character::Tables characterFixture() {
    namespace c=virion::ti2::character;
    c::Tables t;t.analogBoost.filter.curve.fill(0x100000);t.analogBoost.filter.rateWords={1,2};
    t.analogBoost.tuneLow=0x10000;t.analogBoost.tuneHigh=0x20000;
    for(unsigned rate=0;rate<2;++rate) {
        auto& bank=t.fixed[rate];bank.sampleRate=rate?48000:44100;bank.rateWord=int(rate+1);
        for(unsigned i=0;i<bank.selectors.size();++i) {
            const auto topology=*c::fixedTopology(bank.selectors[i]);
            for(unsigned stage=0;stage<topology.sections;++stage) {
                auto& row=bank.profiles[i].sections[stage];
                row=topology.chain[stage]==c::Section::firstOrder?std::array<int,5>{2097152,524288,1048576,0,0}:
                    std::array<int,5>{topology.chain[stage]==c::Section::scaledBiquad?65536:2097152,32768,-16384,1048576,-524288};
            }
            bank.profiles[i].gain=topology.postGain?4194304:0;
        }
    }
    t.widener.denominator.resonance.fill(-0x100000);t.widener.denominator.frequency.fill(0x200000);
    t.widener.denominator.rateWords={1,2};t.widener.resonance=0x400000;
    t.widener.tuneBase=0x8691c;t.widener.tuneStep=0x100000;t.widener.gain={0x7fffff,-0x800000};
    t.speaker.denominator=t.widener.denominator;t.speaker.amountLow=-0x100000;t.speaker.amountHigh=0x400000;
    t.speaker.gain=0x400000;t.speaker.resonance=0x300000;t.speaker.frequency=0x100000;
    t.speaker.tuneLow=0x10000;t.speaker.tuneHigh=0x600000;
    t.vintage3={0x5e6b0,0x5e6b6,4,true,{0x980000,0x980000,0xa80000,0xa80000,0,0}};
    assert(t.valid());return t;
}
} // namespace virion::test
