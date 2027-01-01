#pragma once
#include "virion/ti2_distortion_rate_resource.hpp"
#include "ti2_distortion_native_fixture.hpp"

// Synthetic contracts only. Actual-resource runs read a separate private file.
namespace distortion_native_fixture {
inline virion::ti2::distortion_rate_word::ModernTables modernTables() {
    virion::ti2::distortion_rate_word::ModernTables result;
    result.controls=controls();result.transfer.rate.fill(0x400000);result.transfer.rate[0]=32;
    // Use the observed48kHz coordinate for the clock producer. The generic
    // control fixture's sentinel1 defers its first latch to the final frame of
    // the Cabinet audibility probe; that fixture cannot establish this check.
    result.controls.firstOrder.rateWords[1]=result.controls.denominator.rateWords[1]=0x18b4ec;
    result.transfer.bit.fill(0x400000);result.transfer.bit[0]=8;
    result.unity=result.bitUnity=0x7fffff;result.limit=0x164000;result.reload=128;
    result.tableOffset=1;result.cutoffHigh=-1241210;return result;
}
}
