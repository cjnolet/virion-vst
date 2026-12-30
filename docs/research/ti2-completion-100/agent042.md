# Agent042 — original pitch, phase and excitation source ownership

Actual investigator `/root/agent042_oscillator_source_init`, exclusive slot-b,
staged baseline `d526d292c807d5da14dbc7692a2ccda6981d61c5`.
New owned code, native/original tests, extractor and report only. Engine,
Patch, existing effects, schema, build files and shared DSP are unchanged.
This component does not complete primary oscillator waveform generation or
normal MIDI-to-original-audio rendering. Multi and external input stay excluded.

## Implemented original operations

`ti2_oscillator_source_init.hpp` implements the complete original P4FB02
pitch/drift initializer, its P4FA95/P4FB6C phase/history initialization, and
P4FD85 expanded excitation initialization. The actual part fields, entry Y1,
rate, trigger, previous state, shared-owner flag and global controls are
explicit original words. They are not reconstructed from native floating pitch,
normalized controls or an invented seed.

The type2 branch writes physical Y2C=040000 and returns. A negative physical
Y30 returns without pitch/phase changes. The ordinary branch preserves the
original gated old/target pitch selection, original X26 bit22 marker, X27/Y27
pitch/ramp stores, private table interpolation and X28/Y28/Y29 drift words.
Positive shared ownership copies exactly four L-memory pairs26..29 into the
actual peer before its own phase initialization. Missing peers reject rather
than sharing a native Engine lane by assumption.

Positive initialization clears the actual physical/expanded history cells.
Authored phase zero preserves physical X1A/Y20 and expanded5, including actual
phase-cache results. Nonzero phase applies the original mapping, phase sentinels
and X17/X1D stores. The `preparePhase` bridge connects agent035's actual cache
and shared four-word noise storage to those same canonical phase cells; it does
not instantiate another per-voice random generator.

P4FD85 retains global Y46AC1's early-return behavior, the trigger/type/Split
gates, its clamped original lookup and exact amplitude/attack products.
`initializeSourceCells` composes the actual consecutive P564EA/P564ED calls
with retained state, shared peer and failure atomicity. It does not pretend
to execute the rest of P564CB.

`processExcitation` implements the real P905/P4FD75 word-vector ingress into
Y:C00 after primary oscillators. Its shared sign history is actual global
Y46AC2. The decay loop retains B's complete accumulator fraction across the
whole vector, instead of rounding it to the stored word after every sample.
It preserves the original sign selection, source addition, signed24 stores
and terminal threshold. The accepted graph spans are64/128/256/512 words.
`beginExcitationEpoch` implements P91C's two-word clearing at actual global
P56361. A host callback or voice event does not invent that service phase.
These operations allocate no memory, perform no I/O and introduce no buffering.

## Canonical memory and resources

Quality-owned physical X26/X18/X15/Y15/X16/Y16/X23 are borrowed references to
agent041's `quality_owner::Physical`, not duplicate histories. Remaining
physical source cells retain independent X/Y storage. Expanded state is
**agent043's same `part_control::Expanded`59-word bank**: actual external
base45C80+i*3B, above bridge20000, so equal X/Y offsets alias immediately.
There is no unconditional X-to-Y working copy. R4-relative part fields remain
part inputs and are not merged into expanded offsets with similar names.

The private extractor authenticates the loader and original helper anchors.
Its Y46900..46DFF window is an explicit **memory epoch**, not a universal
immutable curve bank. Extreme literal pitch/key contexts can reach mutable
46AC1/2/3 words beyond the ordinary curves. The backend must synchronize those
actual words before a visit. Missing resource cells reject; zero-filled gaps
are not manufactured. The original differential restores the declared epoch
for independent cases and synchronizes live global cells for retained cases.

The loader P53104 is a literal RTS. `setup53104` checks the supplied instruction
identity instead of inventing a source setup callback. A changed live code epoch
requires its actual behavior; loader evidence does not prove arbitrary runtime
immutability.

## Validation

The maintained `research/check_oscillator_source_init.py` executes original
instructions using the published DSP Lab pin and original OsTIrus interpreter.
Seed420042, successful one-MMU mapping, no stderr/fault and zero tolerance:

- 32,768 P4FB02 pitch/shared-phase initialization cases;
- 32,768 P4FD85 expanded initialization cases continued after the pitch stage;
- 4,096 retained initialization visits across128 release/retrigger scenarios;
- 4,096 P905 excitation vectors with retained state over64/128/256/512 words;
- 1,024 P91C global epoch resets.

Explicit signed24 rails supplement the seeded input cohorts.
The checker compares16,320,512 X/Y word views, including both aliases of all59
expanded cells, with maximum error0. This count includes aliases; it is not a
count of distinct physical memory cells. Native O2 and UBSan pass canonical
state/reference, shared peer, free/fixed phase, epoch, resource/parser rejection,
phase-cache integration and zero-allocation tests.

Failures retained privately include a missing signed24 payload mask before
`sign_extend`, a stale resource epoch after an earlier counter update, temporary
canonical-header draft compilation errors, and sandbox MMU failures. The epoch
failure was resolved by preserving the actual source-memory input, not by
fitting output, inventing a curve or narrowing a threshold to hide the case.
Qualified results supersede all sandbox/fallback-MMU receipts. DSP Lab
workspaces removed every owned executable/object/resource intermediate.

## Remaining waveform and backend work

The actual ordinary primary vector chain is P5640F→P72F. P72F prepares literal
Y46A45/46 and B1A..B24 contexts, dispatches Xpart9 atP876 (685/6A0/6AA/6BC
classic instruction-selection paths), callsP566C6 and reaches JMP430 atP8B2
when its original B gate permits. P430 invokes actual Y46A50/51 callbacks,
uses physical+17/+1D, B1C..B23 and quality-patched P4A3/4A9/4AA, then writes
literal Y:(R6)+ words. The P56421 join subsequently adds OSC3 P4F946,
excitation P905 and shared noise P4FDF2 before filter callbacks.

Agent044 received that direct handoff and owns the primary vector producer.
Original part/control production, shared noise service, actual graph owners,
complete scheduling and their automatic Engine/wrapper integration remain
separate requirements. No native float source, external per-visit arming,
calibrated gain, approximation or silent fallback closes them here.

Private input/code hashes, failed/final receipts and exact replay commands are
retained under campaign `private/ti2-completion-100/agent042/`. Only scalar
provenance is published. No firmware, extracted table or audio is tracked.
