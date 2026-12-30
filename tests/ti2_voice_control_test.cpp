#include "virion/ti2_voice_control.hpp"
#include <cassert>
#include <sstream>
namespace c=virion::ti2::voice_control;
int main() {
    c::PanModulationTable pan;
    for(unsigned i=0;i<9;++i)pan.values[i]=std::int32_t(i*123456)-400000;
    assert(*c::panModulationDepth(pan,0)==pan.values[0]);
    assert(!c::panModulationDepth(pan,-1));
    assert(!c::panModulationDepth(pan,0x7f0001));
    virion::ti2::EnvelopeTables table;table.hasVelocityGuard=true;
    for(unsigned i=0;i<33;++i)table.sustain[i]=std::int32_t(i*200000);
    const c::RawControls raw{64*65536,0,64*65536,64*65536,127*65536,0};
    std::array<std::uint8_t,512> program{};
    program[10]=64;program[188]=64;program[189]=64;program[506]=127;
    const auto imported=c::rawProgramControls(program);assert(imported);
    assert(imported->panorama==raw.panorama&&imported->lfo2Panorama==raw.lfo2Panorama&&
        imported->amplitudeVelocity==raw.amplitudeVelocity&&imported->panoramaVelocity==raw.panoramaVelocity&&
        imported->unisonPanSpread==raw.unisonPanSpread&&imported->inputMode==raw.inputMode);
    program[90]=128;assert(!c::rawProgramControls(program));
    auto prepared=c::prepare(raw,127,table,pan);assert(prepared);
    assert(prepared->amplitudeVelocity==virion::ti2::amplitudeVelocityWord(table,64,127));
    assert(prepared->panBase==0&&prepared->panVelocityDepth==0);
    assert(prepared->velocity==127*66052&&prepared->panControlDepth==127*66052);
    auto changed=raw;changed.panorama=0;changed.amplitudeVelocity=0;
    const auto noteCoefficient=prepared->amplitudeVelocity;
    assert(c::refreshPart(*prepared,changed,pan));
    assert(prepared->panBase==-8388608&&prepared->amplitudeVelocity==noteCoefficient&&prepared->velocity==127*66052);
    assert(c::refreshPart(*prepared,raw,pan));
    const auto bound=c::bind(*prepared,{0x123456,-4567,0,0x7fffff,3});assert(bound);
    assert(bound->amplitudeSource==0x123456&&bound->amplitudeBase==0&&bound->panModSource==-4567);
    assert(bound->amplitudeVelocity==prepared->amplitudeVelocity&&bound->effectiveDirty==3);
    assert(!c::bind(*prepared,{8388608,0,0,0,0}));
    auto external=raw;external.inputMode=65536;assert(!c::prepare(external,127,table,pan));
    assert(!c::prepare(raw,0,table,pan));assert(!c::prepare(raw,128,table,pan));
    table.hasVelocityGuard=false;assert(!c::prepare(raw,127,table,pan));
    std::istringstream good("VIRION_TI2_VOICE_CONTROL 1 1 2 3 4 5 6 7 8 9");assert(c::loadPanModulationTable(good,pan));
    auto saved=pan;
    for(const auto* bad:{"VIRION_TI2_VOICE_CONTROL 2 1 2 3 4 5 6 7 8 9",
                         "VIRION_TI2_VOICE_CONTROL 1 1 2 3 4 5 6 7 8 8388608",
                         "VIRION_TI2_VOICE_CONTROL 1 1 2 3 4 5 6 7 8 9 10"}) {
        std::istringstream stream(bad);assert(!c::loadPanModulationTable(stream,pan));assert(pan.values==saved.values);
    }
}
