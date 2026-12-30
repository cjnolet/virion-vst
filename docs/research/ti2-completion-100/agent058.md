# Agent058: original Filter Bank Ring Modulator1

Actual investigator `/root/agent058_filterbank_ring`, exclusive slot-c,
baseline staged tree `c50291b65f0a7f5eec6fd128ef97b81be224a34e`.
This delivers the dedicated Filter Bank selector1, distinct from oscillator
ring modulation. It does not enable a new approximation or claim complete
normal playback, full-preset fidelity or MPC hardware qualification.

## Original processing and resources

`ti2_filterbank_ring.hpp` implements the P5780A graph's continuous Mix,
Frequency and Resonance coordinates in the original nonnegative signed24
receiver domain `0..0x7fffff`. Shape Left, Shape Right and Slope have no ports
in this graph and are ignored. The resource contains the original frequency,
exponential, crossfade and waveform lookup data plus its scalar constants and
two rate contexts. The extractor authenticates the firmware hash and graph
registration/layout. The parser checks exact version/length/header and word
bounds; it does not authenticate arbitrary caller-supplied payloads. Firmware,
private tables, generated seeds and all raw disassembly remain uncommitted.

The P54E05 Mix guard retains the previous amount. A nonzero-to-zero edit still
executes one complete visit; only current=previous=0 skips the graph. A skipped
out-of-place output retains its preexisting words. Actual input/output alias
flags therefore remain explicit, with no inferred bypass copy.

The control graph applies original nonlinear mix normalization, two lookup
crossfade coefficients, the P59234 rate factor, signed frequency curve and
P5B988 MPYR rate product. Resonance supplies the stereo phase offset. Integer
lookups, saturation, transfer ordering and rounding use the pinned DSP Lab
kernels. No native Hertz, sine generator, guessed phase or fitted gain occurs.

`ti2_fx_oscillator.hpp` retains shared **TI2-specific** P58EFC phase, P59023
phase-offset and P59121/P591CE fixed-wave primitives for other original effect
graphs that actually select these same callbacks. Their explicit inputs include
X54146 and shared Y4A/Y4B, the original zero-rate coefficient, phase words,
vector length and ramp shift. A stamp mismatch consumes the shared random
cells only for nonzero frequency. ADDR is source plus half destination; raw
A1 stores wrap at24 bits. The zero-rate path retains the original A1 feedback
transfer. Offset slewing retains its first fractional increment, then uses the
transferred word increment. The fixed-wave primitive admits only the recovered
Y34=512/Y37=0/Y38=8000 shape; other callback shapes are not silently substituted.

The ring product has its original ASL3/MAC rounding. The dry P5AF90 node's
first MPYR rounds before ASL1; subsequent MPYs retain the fraction through the
shift before their limiting transfer. The approved narrow
`character::GainVector::stepShifted` addition shares the existing ramp owner,
while preserving `step` and `stepAdd`. Wet addition retains the original
combined MACR. Constructor checks cover literal phase/stamp, offset sentinel,
scaled gain sentinel and exact R3/R4 consumption.

## Typed word-output integration

Only selector1's actual P5780A body/ports are admitted. Setup requires the
private Ring resource and explicit `filterbankRingLayout`. Each visited graph
requires `filterbankRingContext` containing actual X54146/Y4A/Y4B. When an output
is not aliased to its input, `filterbankRingOutput` supplies its original buffer
words. Unknown contexts reject; no native clock or random source is invented.

Ring runs at the original Filter Bank position before MAIN high-pass. The
complete runtime stages graph, source, gain, phase and output histories. Only a
successful whole visit publishes them and returns updated shared context in
`Result::filterbankRingContext`. A later POSTMIX rejection followed by retry
preserves exact output/history. A skipped outer MAIN prefix returns no new Ring
context. Retained old graph instances are not reset by constructing a successor.
Processing adds no buffering latency and allocates nothing.

## Original and native validation

Final O2 and UBSan gates each pass two separately named original cohorts:

| Cohort | Exact compared words per run |
| --- | ---: |
| Generated original contexts | 18,110,677 |
| Actual read-only live context seeds | 18,110,677 |

Each cohort contains4,096 constructor cases,32,768 persistent complete graph
visits across all four stereo alias layouts,65,536 independent raw phase/
offset/wave visits, and393,210 exhaustive high-fractional control contexts.
Those latter contexts cover every `0x7f0001..0x7fffff` value independently on
Mix/Frequency/Resonance under both original rate words. Complete graph visits
include2/4/16/64/128-word vectors, zero frequency, silence, stamp changes,
retained phase, fractional control edits and repeated Mix0/max transitions.
Raw primitive cases additionally exercise full signed24 rate/phase/offset
inputs and ramp shifts0..8. Both cohorts use seed580058 with no tolerance,
normalization, alignment or fitted gain.

The second cohort reuses16 actual read-only44.1/48kHz snapshots from both DSPs
at boot, held notes, controller edits and release. These snapshots qualify the
supplied field values, not the producer or update timing. Raw primitive and
high-fractional cases are deliberately repeated between cohorts; their counts
are not presented as unique preset or independent investigator counts. Each
original process has a genuine MMU mapping and no stderr/fault diagnostics.
These are single-DSP instruction checks, not a new full two-DSP audio capture.

Native O2/UBSan checks pass for Ring resources/controls/lifecycle, existing
Character graph/runtime, Vowel, complete word-output and Analog Boost. The
word-output test now checks selector1 against the actual authenticated MAIN
plan. Tests cover missing resources/layout/shared context/preserved outputs,
malformed/truncated/trailing payloads, ignored controls, retained guard state,
scaled first-word rounding, reset/active guards, invalid-word rollback, late
POSTMIX retry and allocation-tracked graph/runtime histories with zero
allocations. These composition tests do not establish full original audio.

Run `research/check_filterbank_ring.py` with `--firmware`, `--original-source`,
`--original-build`, `--output`, optionally `--ubsan` and the actual private
`--live-context-directory`. The [validation summary](../../validation/ti2-completion-100-agent058.json)
records final source/receipt hashes and separate cohorts.

## Retained failures, limits and cleanup

An initial extractor node-count assumption was corrected to the actual19-node
graph. First compilation exposed missing direct shared-header dependencies and
an invalid zero-shift kernel instantiation. Original comparisons then retained
counterexamples for ADDR's precise shared update, the zero-rate A1 feedback
transfer and the first-versus-transferred offset increment. Each original
mismatch was resolved by the actual instruction order; cases and gates were
not removed or relaxed.

The original graph allocator/global producer must still publish actual alias,
shared context, source buffers, service epoch and returned shared words into
automatic normal playback. Full Single preset sound fidelity, graph retirement,
ARM/MPC cost and host streaming remain separate work. Other Filter Bank families
remain unsupported by this component. No commit, dependency change, push,
installation, device access or host restart occurred. DSP Lab workspaces removed
all binaries, seed images, resource payloads and compiler outputs; owned raw
disassembly was removed after preserving its reproduction recipe and scalar
failure receipts. Root must register `ti2_filterbank_ring_test.cpp` in the normal
native completion gate.
