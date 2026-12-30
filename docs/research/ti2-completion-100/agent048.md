# Agent048: original clocked and shared deterministic LFO owners

Baseline staged tree: `289d42873aec6d68b2ec735e4113cf49bff93dda`.
This adds original clocked/shared audio for the three previously qualified
deterministic callbacks: sine P4F525, triangle P334 and square P4F51A.
It implements actual source state and original A/B results, initialization,
shared global scheduling and canonical physical source integration.

## Delivered paths and ownership

`ti2_lfo_clock_source.hpp` implements P305's nonzero-clock branch, P4F64F's
conditional retrigger and P2FC/P4F630's descriptor countdown. The effective
coefficient retains the original MPY/ASL/saturating transfer from X1F74 and
Xdescriptor4. Clocked service clears the physical history before incrementing,
and retriggers only at the actual countdown-zero/R6=C00/flag16-clear join.
The caller supplies actual clock pulse, primary/secondary reset, subdivision,
dispatch and executing-graph words; no tempo, host cadence or delay is inferred.

The deterministic P4F5A0/P4F5FA initializer supports clocked initialization and
positive shared/unison peer copies. It preserves the original template/history
copy order, raw mode thresholds, Y(part-$28) phase offset, envelope/clock early
branch and fixed clock rate basis. Peer copies precede physical callback
initialization in the original; retriggering the physical row consequently does
not retroactively change the peer. Both owners are staged before publication.

`ti2_lfo_clock_owner.hpp` projects Xdescriptor3/4 and physical initializer inputs
directly from the canonical `PartSnapshot`. Its P4F701 service advances shared
descriptor templates in that same snapshot, with the original active-part,
Xpart115 and transport gates. It publishes actual X55FE0..2 and the original
P4F21B/P4F223/P4F22B XB0E/YB0E/XB0F caches, including the X4F1C3 selector.
The explicit original X0 must identify this part; a missing other part owner
is unavailable instead of being treated as this part. Countdown advancement
belongs to this global visit, never each physical voice visit.

The narrow `source_owner.hpp` additions accept explicit clock context on
`service` and `ControlOwner::visit`, and explicit shared initialization context
on `initializeLfos` and `ControlOwner::initialize`. Existing calls retain their
ordinary behavior and rejection of missing clock/shared context. Clocked visits
retain P5648D's four envelopes, Y7..YD output order and the separate LFO3 fade.
Shared initialization uses the actual canonical peer state; no new random seed,
floating LFO or duplicate descriptor owner is introduced. Processing allocates
nothing and missing resources/contexts reject without publishing partial work.

## Two proved initializer corrections

Expanded original checks exposed two old unshared-initializer edge defects:

- The short immediate at P4F5FE is **0x10000**, doubled to **0x20000** for a
  positive shared owner. It is not the integer1/2. The ordinary initializer's
  raw mode threshold is corrected to0x10000, and the new shared path uses0x20000.
  Original register tracing showed raw mode2 selecting the template phase;
  the earlier028 cohort correlated small mode values with reset/bit18 flags
  and did not independently expose this boundary.
- Initial waveform dispatch stores the full flags word into signed24 history.
  The existing initializer now wraps `d.flags` before storing phase history,
  preserving bit23 as the original negative signed24 word.

The native regression and original initializer cohort independently cover both
thresholds and adjacent raw values, all24 flag bits, and signed history stores.

## Qualification

`research/check_lfo_clock_source.py` authenticates and extracts the existing
firmware resources using the maintained extractor, and uses DSP Lab's pinned
installed headers, provenance and temporary-workspace lifecycle. Firmware SHA256:
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
The driver accepts `--firmware`, `--original-source`, `--original-build` and
`--output`; use the campaign's pinned Python environment. Original execution
requires a successful OsTIrus shared-memory MMU mapping.

Final O2 and UBSan original runs each compare **13,812,736 words with zero
error**, seed480048, without fitted gain/alignment or numeric tolerance:

- 131,072 independent original source visits, including actual physical and
  shared-descriptor entries, clock/ordinary services, countdown gates/reloads,
  resets, fractional coefficients, shifts0..7, all three callbacks, six state
  words and original A1/B1.
- 32,768 clocked, ordinary and positive-shared P360/P4F5A0 initializers,
  including negative/zero/positive trigger, raw mode boundaries, all24 flag
  bits, keyfollow/jitter, signed phases and all physical/peer histories.
- 8,192 persistent P4F701 global visits, 64-visit histories, active and retained
  parts, both selector paths, all canonical part words and six shared caches.
- 8,192 continued visits in256 scenarios: actual046 raw receivers at both
  original44.1/48kHz coefficient words, original P359/P360/P376 note entry,
  P4F701 scheduling and P5648D physical source service. Mid-history clock,
  rate and waveform edits, positive peers, primary/secondary resets and LFO3
  fade are included. All canonical part words, all physical/peer LFO state
  words and actual Y7..YD are compared on each visit. The four envelope states
  are independently qualified initial seeds; this does not claim complete
  note admission or oscillator rendering.

Native O2/UBSan checks cover canonical adapters, shared/physical initialization,
missing-context/late-lane atomic rejection, legacy ordinary source tests,
signed24 flag stores, raw mode boundaries and1,024 allocation-tracked persistent
global/physical visits with zero allocations. Full provenance/scalar evidence is
in `docs/validation/ti2-completion-100-agent048.json` and the private campaign
agent048 receipts. Binaries and extracted seeds/resources were removed after
every run; no audio was generated. The initial sandbox `shm_open` failure is
retained separately and is not qualified reference evidence. An early shared
copy checker used the pre-restoration R4 offset; the original reads
Y(part-$28) after restoration. That failed receipt is retained, as is the
original full-flag/mode counterexample and register trace.

## Remaining boundaries

Saw P4F4EB, sample-and-hold P4F549, smooth random P4F55C and custom P4F579
callbacks remain explicit unavailable branches. They need their actual contour,
random-cell/condition-code and private waveform resources and continuation
proof; no deterministic or native floating substitute is selected. This work
does not establish full Single preset/audio parity, MIDI clock acquisition,
complete matrix routing, oscillator/filter/effect integration or the automatic
full renderer. No commits, push, installation or device action occurred.
