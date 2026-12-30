#include "virion/ti2_voice_gain.hpp"
#include <cassert>
#include <sstream>
#include <iostream>
namespace gain=virion::ti2::voice_gain;
int main() {
    // Synthetic coefficient inputs; private original coefficients are exercised
    // by the separate original-instruction checker, never embedded in tests.
    gain::PanCoefficients coefficients{{0x400000,0,0},{0x400000,0,0}};
    gain::Controls controls;controls.amplitudeBase=0x400000;controls.fade=0x400000;
    gain::History history{0x400000,0x200000,0x600000};
    const auto first=*gain::advance(controls,coefficients,history);
    assert(first.targets.left==0x100000&&first.targets.right==0x300000);
    assert(history.gain==0x400000&&history.left==0x200000&&history.right==0x200000);
    const auto second=*gain::advance(controls,coefficients,history);
    assert(second.targets.left==0x100000&&second.targets.right==0x100000);
    controls.effectiveDirty=1;
    auto dirty=*gain::advance(controls,coefficients,history);
    assert(dirty.targets.left==-8388608&&dirty.targets.right==-8388608);
    controls.effectiveDirty=2;
    assert(gain::advance(controls,coefficients,history)->targets.left==0x100000);
    history={-8388608,-8388608,-8388608};
    assert(gain::advance(controls,coefficients,history)->targets.left==8388607);
    controls.amplitudeBase=8388608;
    const auto saved=history;
    assert(!gain::advance(controls,coefficients,history));
    assert(history.gain==saved.gain&&history.left==saved.left&&history.right==saved.right);
    std::array<std::int32_t,4> source{{0x400000,0x400000,0x400000,0x400000}};
    auto flags=std::uint32_t{1};
    assert(gain::dirtySource(source.data(),4,0,0x200000,flags)==gain::SourceStatus::unchanged);
    assert(flags==0&&source[0]==0x400000);
    flags=1;
    assert(gain::dirtySource(source.data(),4,0x7f0000,0x200000,flags)==gain::SourceStatus::ramped);
    assert(flags==1&&source[0]==0x80000&&source[1]==0x100000&&source[2]==0x180000&&source[3]==0x200000);
    source[2]=8388608;auto before=source;
    assert(gain::dirtySource(source.data(),4,0x7f0000,0x200000,flags)==gain::SourceStatus::invalidInput);
    assert(source==before&&flags==1);
    std::istringstream valid("VIRION_TI2_VOICE_GAIN 1\n1 2 3 4 5 6\n");
    assert(gain::loadPanCoefficients(valid,coefficients));
    assert((coefficients.x==std::array<std::int32_t,3>{{1,3,5}}));
    assert((coefficients.y==std::array<std::int32_t,3>{{2,4,6}}));
    const auto table=coefficients;
    for(const char* text:{"VIRION_TI2_VOICE_GAIN 2 1 2 3 4 5 6", "VIRION_TI2_VOICE_GAIN 1 1 2 3 4 5 8388608",
                         "VIRION_TI2_VOICE_GAIN 1 1 2 3 4 5 6 extra"}) {
        std::istringstream invalid(text);assert(!gain::loadPanCoefficients(invalid,coefficients));
        assert(coefficients.x==table.x&&coefficients.y==table.y);
    }
    gain::Controls connected;connected.amplitudeBase=0x400000;connected.fade=0x400000;
    gain::History connectedHistory{0x400000,0x200000,0x600000};
    gain::PanCoefficients connectedPan{{0x400000,0,0},{0x400000,0,0}};
    source.fill(0x400000);flags=1;
    auto result=gain::processVector(connected,connectedPan,connectedHistory,source.data(),4,0,0,0,flags);
    assert(result.status==gain::VectorStatus::applied&&flags==0);
    assert(result.trace.targets.left==0x100000&&result.trace.targets.right==0x300000);
    assert(source[0]==0x400000); // low voice level clears effective dirty before targets
    flags=1;before=source;auto savedConnected=connectedHistory;
    result=gain::processVector(connected,connectedPan,connectedHistory,source.data(),4,0,0,0x50201,flags);
    assert(result.status==gain::VectorStatus::twoPassRequired&&flags==1&&source==before);
    assert(connectedHistory.gain==savedConnected.gain&&connectedHistory.left==savedConnected.left&&connectedHistory.right==savedConnected.right);
    assert(gain::requiresTwoPassSource(0x50201)&&!gain::requiresTwoPassSource(0));
    std::cout<<"PASS voice gain history, source ramp, sentinel, bounds, private resource parser\n";
}
