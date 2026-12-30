# Agent063: original Filter Bank Comb4 signal graph

Investigator `/root/agent063_filterbank_comb`, slot-a, staged baseline
`52b33a39852650497d374795c36b7d5cf48cda77`. This implements the authenticated
selector4 P578D6 signal graph and explicit original-word output admission.
It does not establish automatic Single preset playback or complete allocator,
DMA, adjacent-memory or retirement ownership.

## Recovered signal and control behavior

`ti2_filterbank_comb.hpp` composes original continuous control arithmetic,
P59260's exponential delay coordinate, P5C3C1's capacity producer, two retained
P5C1D3 fractional allpass delay readers, P5C30D ring writers, feedback/gain nodes,
and the original variable-subvector control scheduler. Mix, Frequency,
Resonance and **Slope** are consumed. ShapeLeft/Right have no graph ports and
are ignored, including for validation. Slope supplies feedback. No generic
comb replacement, measured coefficient fit, native Hz mapping or float DSP is
used. Coefficient transfers and interpolation compose DSP Lab's pinned integer
and interpolation kernels.

The original feedback node adds delayed feedback to the input before writing
the ring. The final graph mixes the retained delayed signal with the original
input; it does not replace that delayed signal with the feedback-write signal.
Mix0 still services delay/scheduler/ring state; there is no invented Mix guard.
Fractional interpolation preserves its previous output and the original
arithmetic/rounding boundaries. Retuning retains histories.

The P5B1DE/P5B288/P00F8D scheduler is part of the signal algorithm. Only the
left delay chooses subdivisions. When a vector is shortened, its scheduler
recurses once before the first audio chunk, updates the target using remaining
outer-vector words, and retains the current vector-table configuration at its
final chunk. Omitting that first recursive visit changes actual output. The
native graph retains the preceding outer-vector size and the scheduler's target,
delta and shift words. Original control visits are explicit; there is no host
block or clock inference.

The executing-DSP Y43/Y45 words and Y48-derived minimum shift are explicit
inputs. The resource extractor authenticates the firmware hash, selector body,
registration, ports and graph arities; its private resource has75 lookup/control
words. Parsing validates its version, size, header and word bounds, not the
provenance of an arbitrary supplied payload. Resources remain private.

## Ring ownership, bounds and transactions

Construction requires the actual already-allocated, DMA-populated rings and
cursor coordinates. It copies supplied words rather than assuming cleared
memory. An explicitly absent descriptor is supported: the reader writes zeros,
updates its target history and preserves interpolation history; the writer
returns without inventing allocation. A second bank requires the original
32766-word first bank. Each bank accepts at most32766 words.

`Graph::process` stages into a distinct caller-owned Graph workspace; it publishes
no committed state. `Owner` allocates two Graph instances during construction,
stages from committed state, and commits by pointer swap. Its copies allocate
independent values and belong on the setup thread. On this build Graph occupies
524368 bytes, Owner24 bytes, and its two buffers total1048736 bytes, excluding
allocator metadata. Processing allocates nothing and avoids those large stack
copies. It still copies the complete524368-byte graph into its persistent
workspace per vector. ARM/MPC CPU and memory cost remain unmeasured.

The small standalone ring owner contains its allocated banks, not the entire
original heap. Seven adversarial raw retunes in the4096-case standalone cohort
make the original **single-wrap** AGU read beyond a supplied bank. A mathematical
multiple-wrap modulo produces wrong samples there. Those seven contexts remain
in the checker: native rejection is atomic, and independent instruction-address
tracing proves that each original execution reads outside the supplied bank.
The API rejects that missing-memory context; it does not substitute modulo
samples. Supplying a complete authentic neighboring heap aperture remains work.
All8192 scheduled full-graph visits in each cohort are supported and exact.

Only the actual selector4 body/ports are admitted by `word_output::bindPlan`.
Setup requires private resources, actual rings and original rate/scheduler
context; rendering additionally requires each visit's Y45/minimum-shift context.
Comb runs before MAIN high-pass. Its staged ring, scheduler and gain state commit
only after the full MAIN/POSTMIX visit succeeds. A late missing-coefficient
failure and retry leave committed Comb history and caller output unchanged.
No processing buffer latency is added; the actual delay is part of the effect.

## Qualification

The maintained driver is `research/check_filterbank_comb.py`, with firmware,
original-source, original-build, output and optional live-context-directory and
ubsan arguments. It uses the installed pinned DSP Lab workspace, provenance
and include-discovery APIs; it removes private seed/resource images and binaries.

Each optimized and UBSan build runs two separately reported original cohorts:
generated contexts and16 fresh actual read-only snapshots from both DSPs at
44.1/48kHz. Each cohort compares **448847693 words exactly**, with zero error:

- 655360 control contexts include131072 authored/random cases and every high
  fractional word `0x7f0000..0x7fffff` independently on all four consumed controls
  at both original rate rows in the generated cohort.
- 4096 original constructor cases compare argument consumption, state layout,
  initial zeros, gain/scheduler sentinel behavior and returned pointers.
- 32768 retained standalone scheduler visits with varying original vector sizes.
- 4096 standalone ring scenarios cover full fractional coordinates, first-use,
  retuning, rail delays, one/two banks and reader/writer histories, with the seven
  missing-memory contexts separately traced and rejected as described above.
- 1024 original absent-descriptor cases qualify zero output and exact state.
- 8192 persistent complete graph visits cover2/4/16/64/128-word vectors, both
  rate rows, one/two banks, all four stereo output alias layouts, silence,
  authored/full fractional controls, Mix0/max transitions and complete rings.

Each interpreter process requires a genuine successful MMU mapping, zero fault
or stderr diagnostics and exact words, without gain/alignment/phase fitting.
These are instruction component comparisons, not complete two-DSP preset audio.
Repeated cohorts are not independent investigator or unique preset counts.

Eight native suites pass O2 and UBSan: Comb, Frequency Shifter, Ring, Vowel,
Character graph/runtime, word output and Analog Boost. Native tests cover actual
private resource parsing, malformed payloads, ignored controls, missing context,
empty/invalid rings, retained histories, independent copies, atomic failed
stages/retries, late POSTMIX rollback and1024 allocation-tracked Comb visits with
zero allocations. Word-output checks bind the actual authenticated MAIN plan.

The fresh rate-context observer adds only read-only Y45/Y48 fields to the
existing lifetime-safe snapshots. Each original rate capture has two MMU
mappings, zero faults and finite nonsilent validity audio; no audio file is
written. The snapshots qualify supplied values, not universal producer timing.
Private contexts are retained as active regression inputs.

## Failures and remaining integration

Retained receipts include an interrupted first compile; a missing direct shared
header; an invalid MMU sandbox attempt; short-immediate/resonance and Slope-port
recovery; Y21's original shift-plus7 semantics; impossible negative-delay and
inconsistent vector fixtures; initial scheduler recursion; and the actual
single-wrap neighboring-memory counterexample. Thresholds and comparison words
were not fitted. The seven latter contexts are explicitly counted as unsupported
memory inputs, not word matches.

Aligned P5C422 allocation, actual resource chains and asynchronous DMA completion,
full neighboring heap ownership, service epochs, graph retirement, automatic
renderer integration, complete preset fidelity, host streaming and device cost
remain separate work. Existing approximate normal playback is not promoted.
No dependency change, commit, push, installation or device action occurred.
Root must register `ti2_filterbank_comb_test.cpp` with the normal native gate.
