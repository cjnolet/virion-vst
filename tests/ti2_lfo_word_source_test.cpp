#include "virion/ti2_lfo_word_source.hpp"
#include <cassert>
#include <sstream>
int main() {
    namespace lfo=virion::ti2::lfo_words;
    lfo::State s{0x400000,3,0,0,7,9};
    lfo::Descriptor d{0x400000,0x4f51a,0,0x400000,0,0};
    auto result=lfo::service(s,d,0);
    assert(result && s.phase==0x20000 && s.phaseHistory==0);
    assert(s.rateBasis==0x400000 && s.unusedY0==3 && s.waveHistory==7 && s.randomHistory==9);
    assert(result->bipolar==-0x400000 && result->unipolar==0);
    s.phase=0x7fffff;d.flags=0x20000;
    result=lfo::service(s,d,7);assert(result && s.phase==0x7fffff && result->bipolar==0);
    s.phase=0x7fffff;d.flags=0;
    result=lfo::service(s,d,0);assert(result && s.phase==-0x7e0001 && result->bipolar==0x3fffff);
    const auto phase=s.phase;
    d.clock=1;assert(!lfo::service(s,d,0) && s.phase==phase);
    d.clock=0;d.waveform=0x334;assert(!lfo::service(s,d,0) && s.phase==phase);
    d.waveform=0x4f525;assert(!lfo::service(s,d,0) && s.phase==phase);
    d.waveform=0x4f51a;assert(!lfo::service(s,d,8) && s.phase==phase);
    d.contour=-1;assert(!lfo::service(s,d,0) && s.phase==phase);
    lfo::Resources resources;resources.sine[0]=42;
    std::istringstream bad("VirionLfoWords 1");assert(!lfo::loadResources(bad,resources));assert(resources.sine[0]==42);
}
