# Agent062: original FX shared global ownership

This change supplies one canonical, allocation-free owner for the original
`X54146` marker and `Y4A/Y4B` pair, shared by the recovered FX phase helper,
global service and random-vector node. It is a qualified component; the complete
Engine dispatcher, owner pool and full renderer are not implemented here.

## Recovered behavior

The authenticated loader initializes `X54146` to `0x10000` and both shared-pair
words to `0x400000`. Seven literal program references to the marker are reads:
`P57FAB`, `P58017`, `P580CF`, `P5817E`, `P58215`, `P58EFE`, `P5905D`.
No writer was recovered. This is not proof against every dynamic-address store.
Native code must not invent per-block or per-program marker increments.

At the end of `P53105`, after its musical-clock helpers, `P53111..P5311B`
reloads the shared pair into full accumulators, executes `ADD B,A`, then
`ADDR A,B`, and stores raw `A1/B1`. `ADDR` is full A plus arithmetic-half B;
raw stores wrap to 24 bits instead of saturating. The service runs independently
of selecting Ring. Its exact caller dispatch cadence is a separate integration
requirement, not inferred from host blocks or MIDI clocks.

`P59360` loads full A/B once, then produces pairs with parallel pre-operation
stores: old A1, `ADD B,A`, old B1, `ADDR A,B`. Full signed56 extension and
fraction state persists between pairs; only final raw words are published.
Calling the scalar service repeatedly is different because it reloads words.
For the synthetic initial pair `{1,3}`, four output words are `{1,3,4,5}`
and the final pair is `{9,12}`. The adapter accepts even vector lengths2..512
and an explicit destination offset with complete bounds validation.

The existing recovered `P58EFC` phase helper uses the same canonical context.
On a nonzero-rate first-use marker mismatch, it takes the old Y4A as initial
phase and advances the pair. Zero rate does not consume it. This pair is distinct
from the primary-source noise buffer at `X4C000`; they must not be combined.
Other actual shared-pair consumers, including late-voice fallback, timing
service and other FX initializers, still require their own caller integration.

## Resource and ownership API

`ti2_fx_global_owner.hpp` adds `fx_global::Resources` and `fx_global::Owner`.
The private44-byte resource contains an eight-word format/address header plus
the authenticated bootstrap marker, pair and `X58EEA` zero-rate coefficient.
`extract_fx_global_owner.py` authenticates the firmware hash, loader values and
original instruction anchors before extraction. No firmware or resource bytes
are part of the public patch.

`initialize` explicitly installs the bootstrap; `snapshot` returns no context
until initialization. `restoreActual` explicitly installs validated observed
words. `publish` accepts a validated FX transaction with the same marker.
`serviceGlobal`, `randomVector` and `phase` share the canonical words. Callers
serialize actual original visits; the owner chooses no implicit host clock,
RNG, transport behavior, reset policy or generation. Invalid calls preserve
state/output. Copies have independent value ownership. There is no allocation,
lock, file access or exception in processing methods.

## Exact instruction differential

`research/check_fx_global_owner.py` uses DSP Lab's installed pinned package,
temporary workspace, include discovery and provenance. Original libraries use
the existing authenticated local TI2 reference build. Each O2 and UBSan run
requires one genuine successful MMU setup and empty interpreter stderr.

Each build passes, with zero word error:

| Cohort | Visits |
|---|---:|
| Independent `P53111` scalar cases, signed24 edges and seeded random pairs |65536|
| `P59360` vectors,2..512 frames, offsets and full-buffer sentinel checks |32768|
| Continued global service calls in mixed scenarios |32768|
| Three interleaved FX phase instances, reconstruction every17 visits |98304|
| Compared memory words |21869292|
| Compared full56 accumulators |262144|

The first accepted pair of O2/UBSan runs uses16 pre-existing actual live
contexts. Final O2/UBSan runs use all72 newly observed lifecycle contexts.
Seed620062 fixes the synthetic population. Three-instance scenarios preserve
continuation and interleave zero/nonzero rates, reconstruction and vector
lengths2/4/16/64/128. Native tests additionally cover malformed resources,
uninitialized/invalid calls, marker publication guards, explicit restore,
overflow/fraction preservation, copies/rollback and4096 allocation-tracked
mixed iterations with zero allocations. Register the new
`tests/ti2_fx_global_owner_test.cpp` with `tests/allocation_probe.cpp`.

## Bounded original lifecycle observation

`comparison/reference/fx_global_context.cpp` observes both executing DSPs
through the existing read-only diagnostic adapter. The queued callback retains
heap-owned storage, including after timeout. `capture_fx_global_context.py`
uses the sealed stock-JIT reference build, preserving library hashes, commands,
firmware/source/binary hashes and the private contexts. Each44.1/48k run has
two successful MMU mappings, zero emulator faults and finite nonzero audio
energy. No audio file is written; energy is only a validity check.

The18 observation epochs cover boot, idle, two held notes, filter-bank275
values0/equal0/1/equal1, Character282 values0/equal0/1/equal1, program-change0
twice, CC121 controller reset, note release, transport start with eight clock
messages, stop and released idle. Callbacks render256-frame host blocks;
events have8192-frame settling, initial boot and final idle one second.
Program0 is the same requested program on the second request; parameter writes
use the actual original four-page SysEx protocol.

All72 marker observations are `0x10000`. Every core/rate combination has18
distinct shared pairs. Owner heads/descriptors vary across the cohort;
the observed construction word is0. These are delayed read-only snapshots,
not exact retirement times, complete512-byte live control readbacks or proof
that an old graph was destroyed on an edit. CC121 is a controller reset,
not a cold DSP reset; the two fresh device processes establish fresh startup
at their respective rates. No universal reset claim follows from this cohort.

## Failures and cleanup

The first disassembler script was named `inspect.py`, shadowing Python's
standard library; renaming it prevented the setup failure. A sandbox interpreter
run printed `shm_open failed` despite scalar comparisons passing, and was
rejected; only genuine-MMU runs qualify. An initial lifecycle command had an
overly short process timeout and was interrupted before a result. The next
attempt completed original processing but interleaved ordinary program-loader
logs into streamed JSON; it is rejected as structured evidence. Buffering the
JSON until completion corrected that harness defect; final captures pass.

Private receipts and reproducible recipes remain under
`private/ti2-completion-100/agent062/`. Owned temporary executables, objects,
firmware seeds/resources and raw disassemblies are removed after their scalar
findings/hashes are retained. Final private lifecycle snapshots are deliberately
retained as the regression inputs used by this exact qualification. No commit,
push, dependency mutation, installation or device action is part of this change.
