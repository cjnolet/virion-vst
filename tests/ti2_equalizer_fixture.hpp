#pragma once
#include "virion/ti2_equalizer_resource.hpp"

namespace virion::test {
// Stable authored curves for public routing/state contracts. These are not
// firmware values and cannot establish TI2 audio fidelity.
inline ti2::equalizer::Tables equalizerFixture(){
    ti2::equalizer::Tables tables;auto& r=tables.original;
    for(unsigned i=0;i<32;++i){r.curve[0x46cc1-r.base+2*i]=0x200000;r.curve[0x46cc2-r.base+2*i]=0x100000;}
    for(unsigned i=0;i<17;++i){
        r.curve[0x46d44-r.base+i]=(int(i)-8)*0x40000;
        r.curve[0x46d55-r.base+i]=0x400000;
        r.curve[0x46d66-r.base+i]=0x100000;
    }
    return tables;
}
} // namespace virion::test
