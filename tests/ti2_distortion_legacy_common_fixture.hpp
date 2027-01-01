#pragma once
#include "virion/ti2_distortion_legacy_common_resource.hpp"
#include "ti2_distortion_common_fixture.hpp"

// Mathematical contracts only, never a TI2 fidelity fixture.
namespace distortion_native_fixture {
inline c::LegacyCommonTables legacyCommonTables() {
    const auto common=commonTables();c::LegacyCommonTables result;
    result.controls=common.controls;result.transfer=common.transfer;
    for(auto& gain:result.transfer.gain)gain.fill(0x400000);
    result.transfer.rectifier.fill(0x200000);result.primary.drive.fill(0x400000);
    result.unity=0x7fffff;result.reload=128;result.rateOffset=-26908;
    return result;
}
}
