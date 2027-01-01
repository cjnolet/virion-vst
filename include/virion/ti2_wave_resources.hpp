#pragma once

#include "patch.hpp"
#include "ti2_oscillators.hpp"

namespace virion::ti2 {

enum class WaveResourceStatus { ready, oscillatorTables, waveIdentity, grainKernel };

// The caller supplies validated, immutable resources. A sampled .vwt cannot
// satisfy an authored TI2 oscillator, even if it advertises the same identity.
inline WaveResourceStatus waveResourceStatus(
        const Patch& patch,const OscillatorTables* oscillators,const WaveLibrary* waves,
        unsigned sourceMask=0) noexcept {
    for(unsigned source=0;source<3;++source) {
        if(!ti2WavetableOscillator(patch,source,sourceMask))continue;
        if(!oscillators)return WaveResourceStatus::oscillatorTables;
        if(!waves || !waves->has(patch.wavetableIds[source]))return WaveResourceStatus::waveIdentity;
        if(patch.ti2GrainMode[source]>=4 && !oscillators->hasGrain)return WaveResourceStatus::grainKernel;
    }
    return WaveResourceStatus::ready;
}

}
