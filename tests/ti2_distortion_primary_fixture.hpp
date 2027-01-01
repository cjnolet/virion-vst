#pragma once
#include "virion/ti2_distortion_primary_resource.hpp"
#include "ti2_distortion_native_fixture.hpp"

// Synthetic contract only; actual resources are a separate private input.
namespace distortion_native_fixture {
inline c::PrimaryTables primaryTables() {
    c::PrimaryTables result;result.firstSelector=1;result.controls=controls();result.transfer=legacy();
    result.unity=0x7fffff;result.reload=128;return result;
}
}
