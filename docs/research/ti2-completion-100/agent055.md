# Agent055: original Vowel Filter Bank graph

Actual investigator `/root/agent055_filterbank_resonant`, exclusive slot-c,
baseline staged tree `b09fa85f505e999bfe12a6bd4fb176035b365dd4`.
This implements **selector3 Vowel**. Inspection identified selectors1 Ring
Modulator,2 Frequency Shifter and4 Comb as separate graph families; the
coordinator explicitly narrowed this assignment to complete Vowel recovery.
Those other processors remain separate work, without substitute algorithms.

## Implemented original behavior

`ti2_filterbank_vowel.hpp` supplies a typed private-resource parser, original
continuous control/coefficient producer and retained stereo word graph. Inputs
are original stored signed24/Q16 receiver words, with consumed coordinates in
`0..0x7fffff`, and the actual executing-DSP rate word. No conversion through
native Hertz, normalized resonance or fitted output gain occurs.

The original P57867 graph consumes Mix, Frequency, Resonance and Slope.
Its two13-point formant curves, resonance-dependent spread, slope law and band
weight feed four original P595BD/P5960E coefficient rows. ShapeLeft and
ShapeRight have no ports in this graph and do not alter its processing.
The resource includes original lookup data and the existing denominator surface;
it contains no captured coefficient bank. The extractor authenticates the
firmware SHA and graph/initializer anchors. The runtime parser validates exact
version/header/size and bounds; it does not authenticate arbitrary supplied
payloads by itself. Firmware and extracted payloads stay private.

The two first formants use ordinary P5969B biquads. The second pair uses
P59769, which retains the preceding vector's feedforward coefficients on the
first two samples. Its feedback history receives the limited filtered word,
while the still-wide rounded result is added to the first-formant output before
final output saturation. Treating this as two independently limited parallel
biquads changes original behavior. Construction clears precisely the original
four/six filter words and initializes gain histories to their original sentinel.
Coefficient changes between vectors retain all histories.

The dry gain and wet-add nodes use the original vector interpolation and
sentinel handling. `character::GainVector::stepAdd` adds the dry word before
MACR rounding. A half-way test distinguishes this from separately rounding the
wet product and adding dry afterward. The existing `step()` arithmetic and
bypass semantics are preserved; existing Character graph/runtime checks pass.
Processing and coefficient visits allocate nothing and add no buffering latency.

## Word-output admission

The authenticated plan admits only selector3's actual P57867 body/ports.
The private resource and an explicit `filterbankVowelLayout` are required in
`word_output::Setup`. This layout supplies each original dry input/output alias
relationship, because P5AF59's near-unity bypass depends on that relationship.
It is not inferred from Mix, silence or the native output buffer. Both alias
cases on each channel have independent original checks.

The runtime processes Vowel at the existing Filter Bank position before MAIN
high-pass. Controls update at explicit64-word original visits, with the actual
rate word checked against the resource's44.1/48kHz contexts. Histories are staged
and published only after the complete output visit succeeds. A late POSTMIX
failure followed by a retry preserves exact Vowel history and output. A selector
change needs a separately constructed owner; it does not reset a retained old
owner. Missing resources, missing alias context and invalid controls reject.

## Exact original and native evidence

The final optimized and UBSan original interpreter runs each compare
**22,554,344 words with zero error**, seed550055:

- 4,096 initializer cases,23,552 constructor words, including argument arity,
  four/six zero histories and the two gain-node sentinel formats.
- 32,768 persistent complete graph visits, all four stereo alias layouts,
  both original rate words, vectors2/4/16/64/128, live fractional controls,
  explicit rail controls, repeated Mix0/max transitions and silence.
- 524,280 additional control contexts: all65,535 high fractional coordinates
  `0x7f0001..0x7fffff`, independently on Mix/Frequency/Resonance/Slope, at both
  original rate words.
- 7,798,672 upstream control words,11,140,960 generated coefficient words,
  2,804,728 audio output words and786,432 retained audio/gain history words.

Every original process has a successful genuine MMU mapping and no stderr/fault
diagnostics. These are unmodified original-instruction component executions,
not a complete two-DSP OsTIrus preset render. No tolerance, normalization,
alignment or fitted gain is used.

Native O2/UBSan gates pass for the new Vowel suite, existing Character graph,
Character runtime, complete word-output suite and Analog Boost. They cover the
actual private resource, malformed/truncated/trailing payloads, full-range
controls, ignored shape controls, reset/active-vector guards, missing resources
and layout, literal selector-body admission, invalid/late-failure rollback and
1,024 allocation-tracked mixed Vowel vectors with zero allocations. The
word-output integration retains separate native original-input composition;
it is not claimed as new complete-instrument original-audio evidence.

Run `research/check_filterbank_vowel.py` with `--firmware`, `--original-source`,
`--original-build`, `--output`, and optionally `--ubsan`, using the pinned DSP Lab
Python environment. The driver extracts resources into a DSP Lab workspace,
executes the original graph and native suites, records source/binary/resource/
library hashes, and removes disposable data and binaries on all exit paths.

## Limits and cleanup

The original live allocator must still publish the actual alias/layout, source
ring and control-service ownership for automatic normal playback. Full Single
preset fidelity, live program/retirement captures, ARM/MPC cost and host streaming
remain unqualified. The previous normal native Vowel approximation is not
promoted or altered by this component integration.

An initial inspection script shadowed Python's `inspect` module and was renamed.
The first mathematical comparison matched but was rejected because the checker
printed a diagnostic for an assumed24-node graph; the actual authenticated
graph has22 nodes. The strict final checker requires22 and has no diagnostics.
Both failures are retained privately; no arithmetic threshold was relaxed.

Scalar receipts and the reproduction recipe are retained in the root campaign's
private agent055 directory. All original seed images, resource payloads, binaries,
compiler outputs and DSP Lab workspaces were removed after each run. No audio
files were generated. No dependency change, commit, push, device action or
installation occurred. Root must register `ti2_filterbank_vowel_test.cpp` in the
ordinary native completion gate.
