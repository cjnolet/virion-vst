# Agent052: original coupled internal oscillator, FM, sync and ring

Baseline staged tree `effe872f7cd04ddda3946fb58fa86b49db12e658`.
`ti2_primary_coupled_loop.hpp` implements the ordinary original P470..P4AB
coupled source schedule at64/128/256/512 words. Both primary saw/pulse and
spectral sources run with both secondary families, all three original internal
FM patch families685/6A0/6AA, their independent sync controls and the internal
ring branch. This extends the actual source and canonical-control adapters;
it introduces no floating oscillator, reconstructed phase clock or fallback.

The frontend publishes the real coupling gate from Y(part−1), X(part+D),
the actual FM selector, sync owner and ring patch choice. The coupled branch
primes B1E and B21 from the actual physical source owner; it does not write
the single-source B1D owner. Ring processing consumes the actual X:B1A/B1B and
Y:B1A scratch projection. `Globals` carries those words alongside its existing
Y:B1B projection; `prepare` obtains them from the same `Scratch` owner.
Raw vector callers must supply their real scratch/instruction-profile epoch.

The loop preserves the literal per-sample stride and ordinary output callback.
It does not reuse the old two-step/64-output scheduling assumption. It retains
original first/second deferred coefficient refresh and cold versus warm arming,
source-residual instruction profiles, both FM waveform transforms, raw phase
feedback and sync reset branches. The spectral FM feedback writes the actual
**post-residual** accumulator to the cache. Sync reset stores short-immediate
phase marker`0x7F0000`; integer127 is a different operation. The ring path keeps
its actual shifts, saturated register transfers and two source-amplitude words.

Original qualification uses the pinned published DSP Lab69f0dfb installation,
the authenticated TI2 firmware and genuine OsTIrus MMU memory. Each optimized
and UBSan differential build passes **15,826,944 word comparisons exactly**:

- 16,384 P72F/P566C6 prefixes continued through P430, 9,404,416 words;
- 16,384 raw cold/warm retained P430 vectors, 6,422,528 words, including
  139,466 first-source crossings, independent FM/sync/ring combinations and
  all three source-residual families.

Every run has one successful MMU mapping and no stderr/fault. The final checks
execute the original DO loops unchanged. Diagnostic manually stepped schedules
were used to locate two failures; those diagnostic runs are separate and do
not replace the final instruction comparisons. The raw normalization-shape
cohort uses positive original shape words. An earlier unrestricted synthetic
negative history requested Y469CC outside the bound resource epoch; the native
processor correctly retains `unavailableSourceAddress` for that context rather
than manufacturing a value. The earlier oracle and scalar failure remain private.

The preserved uncoupled original regression separately passes16,384 continued
frontend vectors plus16,384 raw saw/pulse vectors, another15,826,944 words,
including2,048 original null vectors and123,724 crossings. Six native source
suites pass optimized and UBSan, including two new coupled suites: canonical
quality/physical/control composition, repeated state, bounds, full transaction
rollback and zero allocations during rendering. These native fixtures and
original component checks are different evidence cohorts.

The maintained reproducer is `research/check_primary_coupled_source.py`, with
`--sanitize-original` to include the sanitized original/native differentials.
The public scalar receipt is
`docs/validation/ti2-completion-100-agent052.json`. Private receipts preserve
all arithmetic, callback, fixture and recipe failures. DSP Lab removed owned
seed resources, compilers' outputs and binaries after each completed run; no
audio was generated. Owned diagnostic scratch sources were consolidated into
the private evidence or removed. No commits, push, installation or device action.

This closes the ordinary coupled internal classic source/FM/sync/ring **word
component** boundary. Automatic original MIDI playback, actual source-phase and
transport scheduling, alternate quality, internal-noise FM6BC, advanced models,
OSC3/shared noise, high-pitch/tuning branches and complete full-patch/hardware
qualification remain separate. The source renderer still rejects an unavailable
selected context; this component is not a certificate of complete Single parity.
