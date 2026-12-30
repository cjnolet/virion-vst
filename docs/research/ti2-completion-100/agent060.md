# Agent060: original Filter Bank Frequency Shifter2

Actual investigator `/root/agent060_filterbank_frequency_shift`, exclusive
slot-c, baseline staged tree `3e1a5ef7c12f5a7522e1f44c70c874d4573f3c54`.
This implements selector2's actual P5772E graph and explicit original-word
runtime admission. It does not replace another selected model with an
approximation or establish complete normal playback or preset sound parity.

## Recovered processing

`ti2_filterbank_frequency_shift.hpp` composes the actual control graph, ten
P594A8/P594D2 allpass coefficient rows, twenty independent retained P59525
first-order stages, four fixed-wave carriers, original products and stereo
sums, dry gain, wet addition and the history-sensitive P54E05 Mix guard.

The frequency/rate, common phase, stereo offset and fixed-wave callbacks are
literally shared with Ring1, so this model reuses `ti2_fx_oscillator.hpp` and
the previously qualified common control mechanism. It does **not** inherit
Ring1's nonlinear mix amplification: Frequency Shifter uses the direct
crossfade with actual X1F04. ShapeLeft and ShapeRight produce the original
oppositely signed offsets for the second carrier pair. Slope has no port in
this graph and is ignored. No native Hz conversion, sine generator, generic
Hilbert replacement, normalization or fitted gain is introduced.

Each stereo branch has five original allpass sections. Both branches filter
the original input, multiply their independent carrier, store/limit the
original product, and sum before dry/wet mixing. Coefficients are generated
from the original private cutoff constants and two-row curve with P594D2's
specific numerator law; they are not captured coefficient snapshots. The
existing DSP Lab Q22 first-order kernel supplies the original round/transfer
boundary and per-section input/output histories. Controls change at explicit
vector joins while histories remain retained.

Phase generation consumes the actual shared X54146/Y4A/Y4B context. Carrier
phase and three independent offset histories retain their original update and
sentinel behavior, including zero frequency. Nonzero-to-zero Mix still
processes one visit; only current=previous=0 skips. Skipped out-of-place outputs
retain their preceding buffer words. The actual input/output alias relation
and these output words are therefore required explicitly.

The private typed resource nests the already qualified common oscillator and
first-order curve resources plus ten original cutoff words. Its extractor
checks the firmware SHA and original registration, port, node and topology
anchors. Its parser validates version, exact byte count, nested formats, word
bounds and matching rate contexts. The runtime parser does not authenticate
arbitrary caller-supplied data. Firmware, tables and seeds stay private.

## Explicit word-output admission

Only selector2's actual P5772E body and ports are admitted. Setup requires
`filterbankFrequencyShift`, the actual `filterbankFrequencyShiftLayout`, and a
matching original44.1/48kHz rate context. Each visit supplies actual
`filterbankFrequencyShiftContext`; unaliased outputs additionally require
`filterbankFrequencyShiftOutput`. Missing fields reject rather than creating
a clock, phase, buffer initializer or bypass.

Frequency Shifter runs before MAIN high-pass in the existing Filter Bank
position. Mutable filter, gain and phase histories and updated shared context
are staged; only a successful complete runtime visit publishes them.
`Result::filterbankFrequencyShiftContext` returns the shared publication.
A skipped outer MAIN prefix produces no new context. A later POSTMIX failure
followed by retry leaves output and all histories unchanged. Separate retained
instances are not reset by constructing a successor. Rendering allocates
nothing and adds no buffering latency; the allpass network's own phase/delay
behavior remains part of the algorithm.

## Exact checks

Optimized and UBSan original-instruction gates each run two separately named
cohorts: generated original contexts and sixteen actual read-only context
seeds from both DSPs at44.1/48kHz. Each cohort compares **12,642,681 words
exactly**, with zero error:

- 4,096 constructor cases cover original argument consumption, allpass zero
  histories, phase/stamp state, offset sentinel and both gain-node formats.
- 34,048 persistent full graph visits cover all four stereo output alias
  layouts,2/4/16/64/128-word vectors, both original rate words, changing phases,
  zero frequency, silence and repeated Mix0/max transitions.
- 1,280 of the complete visits independently sweep all128 authored values
  on the five consumed controls at both rates, explicitly including the signed
  lower-frequency endpoint. Another1,280 authored scalar-prefix contexts run
  alongside the fractional sweep.
- 655,350 independent high-fractional control contexts exhaust every word
  `0x7f0001..0x7fffff` on Mix/Frequency/Resonance/ShapeLeft/ShapeRight at both
  rate words. Prefix values are checked before their original in-place scalar
  consumers overwrite them.
- Counts per cohort are1,190,665 graph control/coefficient words,2,914,296 audio
  words,1,769,075 retained state words,5,823,968 phase words,25,395 constructor
  words and919,282 additional scalar-prefix words. Repeated cohorts are
  not represented as unique presets or independent investigators.

Every original process has a genuine MMU-backed DSP setup and no stderr/fault
diagnostics. These are single-DSP instruction executions with actual two-DSP
context **seeds**, not new complete two-DSP audio captures or producer/timing
qualification. The signal policy has no tolerance, fitted alignment, gain,
phase or polarity correction.

Seven native suites pass O2 and UBSan: new Frequency Shifter, Ring1, Vowel,
Character graph/runtime, Analog Boost and complete word output. They cover the
actual private resource, malformed/truncated/trailing data, full-range and
ignored controls, retained guard/phase, invalid second-channel lookup rejection,
reset/active-vector guards, actual MAIN-plan binding, required context checks,
late POSTMIX rollback/retry and allocation-tracked processing with zero
allocations. These native composition checks are separate from the original
instruction comparisons.

Run `research/check_filterbank_frequency_shift.py` with `--firmware`,
`--original-source`, `--original-build`, `--output`, optionally `--ubsan` and
`--live-context-directory`, using the campaign's pinned DSP Lab interpreter.
The [validation receipt](../../validation/ti2-completion-100-agent060.json)
records hashes, cohorts and boundaries.

## Failures, cleanup and remaining ownership

The initial private static helper was named `inspect.py` and shadowed Python's
standard module; it was renamed before any qualified experiment ran. A first
sandbox original run matched numerically but failed the strict MMU gate and is
retained as invalid reference evidence. An expanded fractional checker read the
frequency scalar after the following multiply had overwritten that same
original cell; the checker now reads at the correct node boundary, preserving
all cases and thresholds. The processor math required no fitted correction.

DSP Lab workspaces remove binaries, object files, private seeds/resources and
compiler artifacts after each run. Raw disassembly and owned setup caches were
removed after preserving the recovery recipe and scalar/failure receipts.
Only maintained source and compact reports remain; original resources are
unchanged. Root must register `ti2_filterbank_frequency_shift_test.cpp` in the
native completion gate.

The actual graph allocator, shared-global producer, source-buffer ownership,
control-service clock, retirement and automatic normal renderer remain separate
integration work. Full Single preset equivalence, streaming host behavior and
ARM/MPC performance are not established here. No commits, dependency edits,
pushes, installation, device access or host restart occurred.
