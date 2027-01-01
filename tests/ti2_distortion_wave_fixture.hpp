#pragma once
#include <cassert>
#include "virion/ti2_distortion_wave_resource.hpp"
#include "ti2_distortion_primary_fixture.hpp"

// Mathematical contracts only, never a TI2 fidelity fixture.
namespace distortion_native_fixture {
inline virion::ti2::FilterTables waveAtlas() {
    virion::ti2::FilterTables atlas;atlas.hasParallelShaper=true;atlas.hardInputGain=primaryTables().transfer.drive;
    for(unsigned i=0;i<atlas.shaperCurve.size();++i)atlas.shaperCurve[i]=(int(i)-64)*65536;
    atlas.shaperOutputGain.fill(0x200000);return atlas;
}
inline virion::ti2::FilterTables waveEngineAtlas() {
    auto atlas=waveAtlas();atlas.hasHardVoiceSaturation=atlas.hasParallelMix=true;
    atlas.parallelProfile[0]=1;atlas.hardOutputGain.fill(0x400000);return atlas;
}
inline c::WaveShaperTables waveTables() {
    const auto tables=c::WaveShaperTables::bind(primaryTables(),waveAtlas());assert(tables);return *tables;
}
}
