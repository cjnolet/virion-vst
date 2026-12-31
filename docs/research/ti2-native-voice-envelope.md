# Native TI2 envelope control execution

`ti2_canonical_voice_envelope.hpp` implements the actual envelope visit,
filter-envelope/follower selection and the envelope portion of the per-voice
control routine. It consumes the executing canonical descriptor, fractional
level, marker, timer, source and control words and returns the represented
registers with a provisional write journal. It does not construct those words
from UI values or substitute an ordinary four-stage envelope.

The descriptor path preserves linear and multiplicative advancement, the
special internal release descriptors, target clamp and fractional reset,
zero-coefficient return, negative marker dispatch, timed stages, signed48
timer transfer saturation and deferred descriptor advancement. Live descriptor
words are read at each original visit; no copied parameter cache replaces them.

The follower path preserves its first-vector initialization, the two source
registration flags, stereo source selection, eight eight-sample magnitude
windows, original prefetches, peak retention, two state updates and output gain.
The original follower/descriptor choice also determines the returned physical
cursor; the combined prefix preserves that choice for later envelope calls.

`Entry::controls` executes the uncut four-call envelope prefix, including the
canonical part-pointer reloads and Y7/Y8/Y9/Y10 publication. It returns the real
next entry before LFO processing. Missing words, unsupported addressing/clock
geometry and journal exhaustion reject the whole transaction, preserving all
registers, memory writes and continuation output. Processing allocates no memory.

## Reference qualification

Optimized and undefined-behavior-sanitized builds each passed 3,072 scenarios
and 1,317,726 exact tracked-memory/register checks with maximum error zero.
The standalone reference invokes untouched envelope/follower bodies through a
normal call/return sentinel. The prefix reference executes its original calls
without observation cuts and stops at its independently selected continuation.

The authored word-level cohort uses RNG seed 100010, all 55 physical identities,
internal/external parts, linear address modifiers, random fractional levels,
positive/negative/zero coefficients, stage completion, negative markers,
timed entry/expiry, signed48 timer limits, special internal release descriptors,
follower source flags, both stereo choices and first/later vector offsets.
All represented R/M/N, X/Y data and A/B accumulator registers are compared.
These are not full-preset measurements or evidence of ordinary renderer parity.

The input DSP status is SR=0. Clock shifts 0..7 are admitted, matching the
qualified TI2 vector geometry; other shifts reject transactionally. Condition
flags and stack state remain outside the carrier interface. Native tests cover
zero allocations, failed first/middle/last reads, exact rollback/retry, journal
capacity, unsupported entries, invalid clocks and failed address advancement.
The native unit test's zero-filled memory is explicitly a synthetic fixture,
never production canonical-memory policy.

Firmware SHA-256:
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.

Reproduce using the pinned DSP Lab Python environment:

```sh
python research/check_canonical_voice_envelope.py \
  --firmware /path/to/local/TI2.bin \
  --original-source /path/to/local/gearmulator \
  --original-build /path/to/local/reference-build \
  --output /path/to/fresh/private-receipt.json
```

Repeat with `--ubsan` and a fresh receipt. MMU mapping must succeed, and any
reference diagnostics invalidate a run. Private receipts in
`private/voice-controls/` retain source/firmware/input/library hashes,
dependency identity, exact commands, results and cleanup. The initial checker
compilation warning is retained as a failed attempt. DSP Lab workspaces own
and clean extracted seeds and binaries. Static inspection hashes and source
ranges are retained after raw disassembly removal.

The full `make -j6 all test` gate passed against the final source hashes
(201 compiler invocations), including canonical completion, ordinary engine
audio/lifecycle/allocation, presets, import, CLI and extraction checks. The
receipt confirms that its temporary build workspace was removed.

## Remaining production integration

This prefix still returns before the LFO continuation. The complete native
[envelope/LFO/matrix source-word producer](ti2-native-voice-controls.md) now
executes that continuation and is bound to Engine's canonical control setup.
Its word-level interface does not return the firmware's volatile registers.

Ordinary streaming still requires canonical note/oscillator/cache production,
quality/Unison scheduling, retained graph lifecycle, audio-chain sequencing and
MAIN effects. Normal Engine playback still uses its existing paths. No complete
all-fallback-removal, full-preset sound parity, host or hardware claim follows
from these component and control-producer results.
