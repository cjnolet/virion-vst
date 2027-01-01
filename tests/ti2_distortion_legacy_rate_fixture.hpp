#pragma once
#include "virion/ti2_distortion_legacy_rate_resource.hpp"

// Synthetic contract resources only; never original-fidelity evidence.
namespace distortion_native_fixture {
inline virion::ti2::distortion_rate_word::LegacyTables legacyRateTables() {
    virion::ti2::distortion_rate_word::LegacyTables result;
    result.transfer.oldBit.fill(0x100000);result.transfer.oldRate.fill(0x200000);
    result.transfer.firstOrder.fill(0x200000);
    result.unity=0x7fffff;result.rateScale=0x3e8000;result.rateOffset=-26908;
    return result;
}
}
