# Investigator070: remaining common-body distortion

Implemented the additional original MAIN distortion selectors5–7 and12–17
through the explicit original-word boundary. Together with067, the common
body56B80 now admits selectors1–7 and12–17. The distinct bodies56BD5 and56C09
and the postWatch57323 family remain separate.

| Selector | Inner program | Original kernel |
| --- | --- | --- |
|5 Digital|56C64 / legacy PART record3453F4|502CD|
|6 Wave Shaper|56C64 / legacy PART record7453F8|50297|
|7 Rectifier|56C64 / legacy PART record0453FC|502E6,503B0,503EE|
|12 Wide|56CB6|5BD94|
|13–14 Soft/Hard Bounce|56D45 /56D5F|5BD34|
|15–17 Sine/Triangle/Sawtooth Fold|56D79 /56D93 /56DAD|5BE0C|

The maintained additional component is `ti2_distortion_common_word.hpp`.
It recovers the separate drive/gain producers, Digital's scaled clipping,
Wave Shaper's raw address-word wrapping and fractional table interpolation,
Rectifier's nonlinear stage and fractional first-order producer/history,
Wide's signed56 accumulator wrapping, Bounce's overflow pre-pass and distinct
lookup records, and Fold's unbounded A1 address-word extraction. Type-specific
control and lookup records remain in the extracted private resource.

P5BCCF preserves its extended accumulator after a limiting Y1 move; prematurely
limiting that accumulator changes later drive coefficients. Wide's arithmetic
can wrap its signed56 accumulator under extreme retained controls. These
behaviors use DSP Lab's signed-word/interpolation/integer-transfer APIs with
explicit target arithmetic; no analytic curve approximation is substituted.

The actual legacy wrapper56C52 sets M6=63 and N6=2 before calling506DE. This
circular addressing is necessary for Rectifier's nonlinear pass to return R6
to the same vector before its first-order pass. An initial linear-address
fixture incorrectly suggested it filtered neighboring memory. The real wrapper
and unchanged guard cells disprove that hypothesis; the failed fixture remains
recorded privately.

## Actual history and resource ownership

Legacy PART selection is distinct from the retained graph's selected template.
`commonLegacyOwner` decodes the authenticated additional owner words, while
common graphs1–7 execute the explicitly supplied legacy record1–7. Other
legacy records reject rather than being reinterpreted. A retained common graph
encountering legacy records8–11 remains an explicit boundary for the separate
rate-family implementation. Modern selectors12–17 execute their own programs,
including Wide's current-plus-previous gate and the other families' cooldown
histories.

Rectifier's four histories are actual PART X35/Y35/X36/Y36, shared across
retained old/new graphs. Standalone `Graph` therefore requires the actual
legacy history on **every** Rectifier visit and returns its resulting words.
Its last output is not an independent canonical owner. `SingleOutputOwner`
holds the canonical PART history for the typed word-output path; all retained
`Runtime` graphs consume that same owner. It rejects a first Rectifier visit
without actual history. `publishLegacyDistortionHistory` supplies explicitly
serviced receiver/reset results. Constructing a graph never resets those PART
words. Render updates stage and commit with POSTMIX; failed retries cannot
advance shared history.

`CommonResources` contains the actual Wave Shaper neighborhood, folding
neighborhood, gain tables, Rectifier table and modern type records. Masks keep
unavailable lookup cells explicit. Loader-only extraction leaves the Wave
Shaper neighborhood unavailable; a live-context extraction supplies the actual
observed epoch. A visit can replace the setup snapshot through
`Visit::commonDistortionResources`. Unknown accesses reject the whole vector
without changing caller output or histories.

The read-only observer captured112 core snapshots across44.1/48kHz and requested
selector/drive edits. Every observed wave/folding/Rectifier cell matched its
loader value; this observation does not prove universal immutability. The
retained runtime resource is explicitly tied to its observed epoch. Random
DSP-thread PART snapshots are not selected-route parameter readback, so no
requested edit is promoted to an automatic graph/control ownership claim.

## Qualification

[Scalar validation](../../validation/ti2-completion-100-agent070.json) records
frozen-source O2 and O2+UBSan checks using actual44.1kHz/core0 and48kHz/core1
memory epochs. Each original instruction run has genuine MMU mapping, zero
emulator faults and empty stderr. Per build:

- 32,768 modern inner contexts:65,536 control and2,097,152 audio words.
- 16,384 legacy contexts:32,768 control,2,097,152 audio and65,536 PART history
  words, with signed histories, fractional controls and actual circular wrapper.
- 73,728 continuous graph vectors:9,437,184 audio,1,474,560 state and294,912
  producer words across all nine additional selectors.
- 131,072 actual null words and4,096 actual reset-history words.
- Maximum compared word error0; no unavailable vectors with complete actual
  resource neighborhoods.

The original tests include signed/full-range arithmetic, alias and separate
inner buffers, silence, Mix0, near-full-wet thresholds, gate cancellation,
changing coefficient histories, original resets and unchanged legacy guards.
Native tests cover every added type's plan/admission, before-HP ordering,
resource overrides, invalid/missing-resource rollback, copied graphs/workers,
dormant prefixes, canonical old/new PART-history interleaving and late POSTMIX
failure/retry. Rendering allocates no memory. The no-argument native mode uses
synthetic contract resources; the explicit argument mode uses extracted private
resources. Existing primary distortion, word-output, Analog Boost, Cabinet and
Widener native regressions pass in both builds.

The earlier arithmetic, coefficient and resource-parser failures, rejected
linear wrapper fixture, rejected independent graph-history design and bounded
command interruptions remain recorded. Generated binaries, seeds, temporary
objects, raw listings and duplicate context logs were removed after retaining
recipes, hashes and scalar diagnostics. Actual-context regression fixtures stay
private and ignored. No audio is retained.

## Reproduction and limits

Use the campaign's pinned DSP Lab69f0dfb environment with
`research/capture_distortion_common_context.py`,
`research/extract_distortion_common_word.py` and
`research/check_distortion_common_word.py`. The checker requires an actual
`--live-context FILE --epoch N --core N`; `--ubsan` enables the sanitizer build.
Private receipts and context fixtures are in `private/ti2-completion-100/agent070/`.

Actual receiver/control scheduling, canonical PART service publication,
resource-epoch publication and automatic renderer integration remain caller
prerequisites. This qualifies these explicit components and typed admission;
it does not establish full-preset, host/device, CPU or universal TI2 parity.
There is no Engine/effects, Makefile, schema, installation or publication change.
