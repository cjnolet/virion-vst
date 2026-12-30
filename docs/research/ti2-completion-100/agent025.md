# Agent 025: original AMP descriptor owner

Implemented a separate original integer AMP descriptor machine in
`include/virion/ti2_amp_envelope_owner.hpp`. It does not use the native audible
envelope, a normalized floating value, or its interpolation ramp. Existing
`AudibleEnvelope` entrypoints and shared Engine/Patch/gain/build files are unchanged.

This closes descriptor initialization, ordinary and internal stage arithmetic,
marker delay/jump handling, shared sustain descriptors, and the per-owner-visit
return-word boundary. **It does not close original voice allocation retirement
or establish complete-instrument fidelity.** Those remain integration gates.

## Original source and ownership

Firmware SHA-256:
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
Uses the user's original internal/program instructions and existing DSP Lab
`reconstruct_dsp` loader reconstruction. No firmware/table contents are embedded.

* P4F3CF initializes AMP only. Negative X49238 leaves every field alone. Zero
  installs `partR1-40` and clears Yvoice+1 while preserving both level words.
  Positive additionally writes Xvoice=`1000`; **Yvoice's fractional word is
  preserved**, not cleared. Lvoice+2 timer is always preserved.
* P563F0..F2, reached when X1F84 is nonzero, changes the release pointer to
  `partR1-3C`. It does not zero the level, marker, or timer.
* P29B obtains Xvoice+1 as the descriptor address. P1DF selects target address
  offset zero below4000 and169 for external descriptors. Lvoice is the exact
  48-bit level; Yvoice+1 is the marker and Lvoice+2 the countdown.
* Ordinary nonnegative-target stages reuse existing `stepEnvelope` unchanged.
  Completed stages advance exactly once and do not execute their successor
  during the same visit.
* For B12/B14 falling stages, BSEQ at P2AF/P2B2 is a conditional subroutine
  **call**. P2BC..BE preadjusts B, cancelling the following multiplicative MAC
  and leaving a linear decrement by the saturated shifted coefficient. The
  initial hypothesis that this path returned A=the pointer was rejected by
  interpreter differential evidence and corrected before delivery.
* P2C8..E4 negative-target stages: inactive F00000 markers with nonnegative
  coefficient initialize the countdown and marker; negative coefficient leaves
  them alone. Other inactive negative-target descriptors jump by subtracting
  their coefficient from the pointer. Active markers decrement the 48-bit
  timer by `(1<<Y4856B)<<24`, clearing/advancing only when negative. A zero
  countdown therefore holds for another visit. No ordinary level update occurs.
* P2E5 returns the post-update Xvoice high word in A and advances R0 by3.
  P56493/494 publishes that return to Y7 before subsequent envelope and matrix
  callbacks. Agent023's `VectorSources.amplitudeEnvelope` consumes the raw
  producer word after the relevant later source/matrix operations.

The original AMP template is X/Y C00..C05. P5628E..299 copies the original
part template, with external Y data at offset169. Its AMP sequence is attack,
decay, slope, negative-target jump back to slope, release, terminal marker.
`research/extract_amp_envelope_descriptors.py` extracts the user's private six
template pairs and B12..B19 pairs into a private `VirionAmpDescriptors 1` resource.
`Descriptors` resolves only these proven addresses and rejects unknown pointers.
No descriptor bank is fabricated from the audible adapter's stage enum.

## Live changes and cadence

`initialize`, `release`, `retargetSustain`, and explicit descriptor setters
preserve the original state words they do not write. Existing attack/falling/
sustain/slope control-table helpers remain the conversion authority. Slope
target input is explicit because raw64 preserves its prior target, while the
other raw branches write their original directional targets; coefficient
rounding must not be used to infer that raw branch.

P4F48C..49C refreshes B18 from the part slope descriptor and B16 from the
current sustain plus the original sign-dependent transition coefficient.
P4F474..487 repoints matching-part voices currently at the part slope descriptor
or B16..B19 to B16. Other voices/stages stay unchanged. The owner scans the
actual voice list; this component provides the per-voice decision. The shared
sequence runs B16 transition, B17 delay, B18 slope, B19 jump back to B18.

`service(State&, Descriptors const&, shift)` resolves one descriptor and returns
one raw signed24 A1 word per **actual original owner visit**. It does not own
an invented sample clock. Pass the original Y4856B, preserving real owner
dispatch order and event phase; observed ordinary16-frame service uses shift2.
No claim is made that every original graph uses that same service cadence.
FILTER/ENV3/ENV4 have separate initialization and additional graphs; their
behavior is not generalized from this AMP owner. External-input graphs and
Multi are outside this work.

## Verification

Final native test and UBSan test pass, with `-std=c++17 -O2`, warnings as errors
for the native target. Original checker uses OsTIrus interpreter execution and
the existing local static libraries, with exact comparison (no numeric tolerance):

* 10000 initializer cases, all six state memory words.
* 90000 ordinary, marker, jump and B12/B14 descriptor visits across shifts0..7,
  all six state words plus returned A1.
* 8192 persistent original-template sequence visits covering release pointer
  events, zero/positive retriggers, all B12..B19 entries and shifts0..7; exact
  state, return word and R0+3. Event mutation is applied before the corresponding
  owner visit; this is not a full MIDI scheduling/event-grid qualification.
* 4096 P4F48C..49C shared slope descriptor updates.
* 4096 P4F47A..487 matching/mismatching part live sustain repoint decisions.

The initial sandbox attempt printed `shm_open failed, err 1`; that is not the
valid mapping result. Repeated final checks ran with escalated shared-memory
access and printed `MMU based DSP memory setup successful` (oneMMU). The first
strict native build caught misleading indentation in the resource loader; it
was corrected. No full instrument observer/render was run, so there is no
twoMMU,512-word readback, golden/repeat/observed audio or complete-device claim.

Private recipe and scalar receipt:
`private/ti2-completion-100/agent025/run.py`, `receipt.json` in the root
integration checkout. Receipt records commands, source/input/resource hashes,
stdout, exits and verified DSP Lab workspace cleanup. Scratch binaries and
extracted descriptor data were deleted by `audio_workspace()`; retained sources,
recipe, report, scalar receipt and patch suffice to reproduce the result.

## Remaining exact boundaries

Original allocation retirement is not proven here. In particular P53501's
level100 comparison belongs to **retrigger selection**, forcing X49238 under
the original condition; it does not establish a quiet-release retirement rule.
This owner never retires a voice at a guessed threshold or zeroes a pending
state/ramp. The caller must supply the independently recovered original owner
retirement decision. Complete note allocation, event dispatch phase, all voice
graphs, matrix effects on published Y7, and Engine gain integration are likewise
outside this component's verified scope. Do not replace the native audible
adapter or claim full AMP output integration solely from these component passes.
