# Agent047: actual primary control frontend

`ti2_primary_control_frontend.hpp` implements the ordinary P72F/P566C6 producer ending at P430. It derives B1A..B27 and Y46A45..60 from the original part X/target Y segments, physical fractional pitch/glide/drift histories, shared globals, and the seven actual `source_owner::Sources` outputs. It accepts live waveform descriptors, shape, pitch modulation, keyfollow, source mix and pulse controls without replaying a captured work cache or converting a native floating frequency.

`ti2_primary_control_source.hpp` composes this frontend with the original primary spectral vector using the same canonical quality041, initialization042 and additional044 physical cells. Five previously uncovered physical cells require actual startup/rebuild values. The whole prefix/vector transaction commits no state or output on rejection. Both APIs allocate nothing in rendering.

Recovered arithmetic boundaries:

- P78C's ALU `TFR A,B` retains the complete accumulator; P842's parallel `MOVE A,B` transfers a saturated24-bit word. Retaining the fraction at P842 creates a persistent one-word control error.
- X/Y566C2 are one shared external cell, represented by descriptor-bank offset16. They are not separate X/Y histories.
- Dirty pitch is bit22 in physical X26. L26 retains the low24-bit fraction when clearing the marker and advancing glide.
- Drift overflow flips the actual Y2A increment using the actual X4C000 word. No new RNG or clock is inferred.
- Primary callbacks559 and secondary564/584 are selected by the actual modulated shape, with literal P8D0 secondary correction. P8F5 pitch/gain clamping and actual part descriptor values prepare the vector.

Qualification used the pinned DSP Lab69f0dfb environment and the unmodified original interpreter with genuine MMU mapping. The seed470047 cohort ran16,384 prefixes continued through P430, comparing9,404,416 output, physical, cache, global and descriptor words with zero error. It covers all64 waveform descriptors, persistent live shape/wave/mix/keyfollow changes,64/128/256/512-word graph spans, three source-mix residual profiles, three original coupling patch-selector bodies, fractional/dirty glide, and both drift overflow reversals. The O2 and UBSan native tests pass, including canonical owner composition, full transaction rollback after a missing vector resource, and zero allocation.

This is not automatic MIDI playback or full Single-mode parity. The caller must supply the genuine source service phase, actual quality epoch, part receiver output and physical owner. Raw oscillator receiver projection remains separate from this frontend. Primary saw/pulse54A, active coupling/FM/sync, alternate quality, model111, advanced127, selected tuning-mapP5325F and source pitch beyond the admitted range reject explicitly. Source graph transport/phase ownership remains open. No claim is made about ARM/device timing or complete two-DSP audio.

The original comparison recipe is `research/check_primary_control_frontend.py`; firmware and extracted seed words remain private. Private receipts preserve initial arithmetic/memory-ownership failures and the corrected final run. DSP Lab workspaces removed all disposable binaries and seed dumps after each attempt.
