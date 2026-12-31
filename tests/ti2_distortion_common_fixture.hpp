#pragma once
#include "virion/ti2_distortion_common_resource.hpp"
#include "ti2_distortion_native_fixture.hpp"
namespace distortion_native_fixture {
inline c::CommonTables commonTables() {
    c::CommonTables t;t.controls=controls();t.unity=t.coordinate=0x7fffff;t.offset=0x164000;t.reload=220500;
    for(unsigned i=0;i<t.transfer.folding.size();++i) {
        t.transfer.folding[i]=(int(i)-259)*8192;t.transfer.foldingKnown[i]=1;
    }
    // A mathematical fixture with zero at both record centers, so unrelated
    // stereo-isolation tests do not mistake an artificial curve DC for crosstalk.
    t.transfer.folding[192]=t.transfer.folding[388]=0;
    t.transfer.record={{{{0x5c0d8,1,0x60000}},{{0x5c014,192,0xd7356}},{{0x5c0d8,3,0x98adc}},
                        {{0x5c014,128,0x9e87a}},{{0x5c0d8,2,0x60000}},{{0x5c0d8,1,0}}}};
    return t;
}
}
