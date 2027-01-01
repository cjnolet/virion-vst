#pragma once
#include "virion/ti2_distortion_spice_resource.hpp"
#include "ti2_distortion_native_fixture.hpp"

// Deliberately synthetic control/transfer data for routing and lifetime tests.
// Fidelity runs read a separate authenticated private resource.
namespace distortion_native_fixture {
inline virion::ti2::distortion_spice_word::Tables spiceTables() {
    namespace s=virion::ti2::distortion_spice_word;
    s::Tables result;result.controls=controls();
    result.controls.frequencyBase=0x7fffff;result.controls.frequencyScale=0;
    result.controls.firstOrder.rateWords[1]=result.controls.denominator.rateWords[1]=0x18b4ec;
    auto& resource=result.transfer;resource.known.fill(1);resource.words.fill(0x400000);
    for(unsigned table:{0x55608u,0x5565au,0x556a3u,0x556a9u,0x556ffu,0x55705u,0x55764u,0x5576au,0x55770u})
        resource.words[table-s::Resources::base]=4;
    for(int i=-64;i<=64;++i)resource.words[unsigned(0x5581f+i)-s::Resources::base]=i*65536;
    resource.words[0x55860-s::Resources::base]=0x5581f;
    resource.words[0x55861-s::Resources::base]=64;
    resource.words[0x55862-s::Resources::base]=0x120000;
    resource.wideRecord={0x5c0d8,1,0x60000};
    result.unity=result.coordinate=0x7fffff;result.offset=0x164000;result.lookupOffset=1;result.reload=128;
    return result;
}
}
