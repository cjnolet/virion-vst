# Investigator067: primary distortion word family

Implemented original distortion selectors1–4 (Light, Soft, Medium, Hard) through
an explicit original-word boundary. The distinct MAIN selector is table56B39,
raw receiver228, before HP. All four use common template56B80 and its legacy
wrapper56C64/P506DE/P0B62. Table57323, raw266, is a different four-choice branch
after the watchdog; its existing immediate-null restriction is unchanged.

The maintained components are
`ti2_distortion_classic_word.hpp`, `ti2_distortion_classic_controls.hpp` and
`ti2_distortion_classic_graph.hpp`. They recover the legacy address/fractional
curve transfers, separate X34/Y34 control law, nested5AC7A treble producer,
P143 exponential interpolation, original first-order coefficient construction,
highcut interpolation/595BD/595F1 producer, dry/wet MPY split and gain histories,
two54E23 cooldown histories, scaled treble first-order processing, highcut
biquads and final wet/dry MACR. The scaled first-order stage composes DSP Lab's
shifted second-order kernel with zero b2/f2. Only the original two first-order
history words persist; projected extra fields cannot affect a later visit.

`legacyOwner` decodes actual retained part X33/X34/Y34. This is separate from
X5669F's graph selection; selecting the common template does not establish
which legacy part record P506DE will consume. Its actual zero-record return is
also qualified. No other legacy record is reinterpreted as a primary curve.

The typed word-output adapter admits only selectors1–4 with the authenticated
common body, keeping global-pre/chorus and other distortion paths unavailable.
It processes distortion after Filter Bank and before HP, only on the original
prefix visit. It clones/commits histories with the rest of POSTMIX, preserving
retry, copy and dormant-prefix behavior. There is no allocation, float bridge,
new latency, Engine/effects integration, Makefile or schema change.

## Resource ownership finding

The four curve centers have a wider reachable lookup aperture than their
central immutable bank. Extreme original input/drive words can read outside
that bank. A zero-filled reset emulator initially matched those reads, but
actual two-DSP startup captures disproved the static resource assumption:
231 words in the broad neighborhoods are absent from the loader image, and
70 of those were nonzero in the initial live observation. Populated loader
words beyond the central curves can also change after boot.

The extractor therefore certifies only immutable bank4545B..45C62 in a
loader-only resource. Unavailable entries have an explicit mask; their zero
placeholders are never consumed. Live-context extraction can supply the full
actual neighborhood at an explicit observed epoch. Runtime visits can replace
the setup neighborhood with `Visit::classicDistortionResources`. The caller
must publish the actual neighborhood if any addressed neighboring cell changed;
a previous snapshot is not a universal static curve bank. Unknown accesses
reject the entire vector without changing histories or caller output.

The read-only observer exercised52 core snapshots across44.1/48kHz and requested
selector/drive edits, retaining actual neighborhood words privately. These are
memory-resource observations. A random DSP-thread snapshot's current part need
not be the edited active owner, so requested edits are **not** reported as
selected-route readback. The central bank and actual rate cells matched their
loader sources across every observed core/epoch. Original instruction checks
then consume the actual captured neighborhoods, rather than substituted zeros.

## Qualification

[Scalar validation](../../validation/ti2-completion-100-agent067.json) records
frozen-source O2 and O2+UBSan results, genuine single-DSP MMU mapping and zero
faults/empty stderr. For each full-neighborhood cohort:

- 16,384 legacy cases;1,402,300 audio words,32,768 control words and65,536 retained
  legacy-owner words, using2/4/16/64/128-word callbacks and fractional controls.
- 131,072 null-path words.
- 8,192 continuous common-graph vectors;1,048,576 audio and147,456 state words,
  including negative/full-range arithmetic, silence, exact cooldown null sums,
  Mix0, the near-full-wet threshold and changing coefficient histories.
- 2,129,888 coefficient words, including262,140 dense high-fraction contexts
  spanning both producer axes and both original rates.
- Maximum compared word error0; no unavailable vectors when actual complete
  neighborhoods are supplied.

The loader-only cohort deliberately rejects1,324 vectors whose addresses leave
its certified aperture. It compares1,273,292 available audio words exactly and
does not claim full-neighborhood coverage. The sandbox fallback run, initial
zero-hole hypothesis, checker compiler rejection and mismatched two-DSP
log-adapter rejection remain recorded as failed/unqualified attempts.

Native checks cover resource parsing/copies, unavailable-word and invalid-input
rollback, allocation-free processing, exact plan selection, before-HP ordering,
POSTMIX failure/retry, copied graphs/workers and dormant-prefix state. Existing
word-output, Analog Boost, Cabinet and Widener regressions pass in both builds.
This is component qualification, not full-preset, host/device or CPU acceptance.

## Reproduction and remaining work

Use the campaign's pinned DSP Lab69f0dfb environment. The maintained entry points
are `research/capture_distortion_classic_context.py`,
`research/extract_distortion_classic_word.py` and
`research/check_distortion_classic_word.py`. The last accepts the same original
firmware/source/build arguments as the other campaign checkers, plus
`--live-context FILE --epoch N --core N` and optional `--ubsan`.
Private receipts and the necessary actual-context regression fixtures are in
`private/ti2-completion-100/agent067/`, copied to the campaign root. Generated
binaries, seeds, disposable disassembly and the interrupted owned workspace
were removed; raw context logs were consolidated into retained snapshots plus
small diagnostics. No audio is retained.

Remaining distortion selectors and original inner wrappers:

| Selectors | Family | Inner wrapper | Outer body |
| --- | --- | --- | --- |
|5–7|Digital, Wave Shaper, Rectifier|56C64/P506DE, different legacy records|56B80|
|8–11|Old Bit/Rate Reducer, Low/High Pass|56C64/P506DE, different legacy records|56BD5|
|12|Wide|56CB6|56B80|
|13–14|Soft/Hard Bounce|56D45/56D5F|56B80|
|15–17|Sine/Triangle/Sawtooth Fold|56D79/56D93/56DAD|56B80|
|18–19|Rate/Bit Reducer|56DC7/56DEE|56BD5|
|20–25|Mint/Curry/Saffron/Onion/Pepper/Chili|5560F/55661/556B0/5570C/55777/557C1|56C09|

Automatic real program/control scheduling and publication of actual live lookup
neighborhoods remain integration prerequisites. No single explicit component
closes complete Single-mode playback or the separate postWatch family.
