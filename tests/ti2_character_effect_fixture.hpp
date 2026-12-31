#pragma once
#include "virion/ti2_character_effect.hpp"
// Synthetic, deliberately nonidentity coefficients; never a fidelity fixture.
inline auto characterEffectFixture() {
    namespace c=virion::ti2::character;
    auto r=std::make_shared<c::EffectResources>();
    for(unsigned i=0;i<2;++i) {
        auto& b=r->fixed[i];b.sampleRate=i?48000:44100;b.rateWord=int(i+1);
        for(unsigned p=0;p<b.selectors.size();++p) {
            const auto t=*c::fixedTopology(b.selectors[p]);
            for(unsigned s=0;s<t.sections;++s)b.profiles[p].sections[s]=
                t.chain[s]==c::Section::firstOrder?std::array<int,5>{2097152,524288,1048576,0,0}:
                std::array<int,5>{t.chain[s]==c::Section::scaledBiquad?65536:2097152,32768,-16384,1048576,-524288};
            b.profiles[p].gain=t.postGain?4194304:0;
        }
    }
    auto& w=r->widener;w.denominator.resonance.fill(-0x100000);
    w.denominator.frequency.fill(0x200000);w.denominator.rateWords={1,2};
    w.resonance=0x400000;w.tuneBase=0x8691c;w.tuneStep=0x100000;w.gain={0x7fffff,-0x800000};
    auto& s=r->speaker;s.denominator=w.denominator;s.amountLow=-0x100000;
    s.amountHigh=0x400000;s.gain=0x400000;s.resonance=0x300000;
    s.frequency=0x100000;s.tuneLow=0x10000;s.tuneHigh=0x600000;
    return r;
}
