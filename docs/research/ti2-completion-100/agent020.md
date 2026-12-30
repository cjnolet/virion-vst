# Agent020: original XFade controls, coefficients and word processor

Actual investigator: `/root/agent020_filterbank_xfade`. Delivery is relative to
staged tree `809ddf77282f673f5f4c49039174ecf27c2fd792`; preceding staged work is
preserved. This adds a native original-word processor for Filter Bank selectors
5–8. It composes the existing DSP Lab exact fixed filter kernels and agent022's
independently recovered denominator generator. No approximate XFade/BP model,
captured-coefficient bank, embedded firmware table or float scaling is used.

## Recovered and implemented

`research/extract_filterbank_xfade.py` authenticates the supplied firmware SHA,
selector table, seven receivers, registration wrappers, stereo port identities,
descriptor arities, coefficient/audio ordering and audio-node multiplicities.
Descriptor payloads are parsed as graph data. They are never executed as DSP.
Its private output includes the original helper recipe and a 383-byte resource
containing 117 original generic lookup/control words. The bounded native loader
rejects wrong format, sizes, versions, trailing data and invalid control fields.
No table payload belongs in a source patch or public report.

The original selector 5 “1 Pole XFade” and selector 6 “2 Pole XFade” both use
P5969B second-order audio nodes. Selectors 7 and 8 repeat that node twice and
three times per channel. They share the original coefficient row; the model
difference also includes its slope scaling. `ti2_filterbank_xfade_controls.hpp`
ports the consumed control graph, including signed immediates, saturating word
transfers, original table interpolation fractions, distinct low/high versus
band weighting, and selector 5's three shape tables. `xfadeNumerator` ports
P59674's basis-weight numerator combination while retaining accumulator
fractions until the original transfers. All coefficient arithmetic is integer.

`XFadeProcessor` composes those controls with agent022's P595BD denominator
and the native `XFadeGraph`. `construct()` explicitly initializes four history
words per section/channel; `controls()` changes coefficients without clearing
history and rejects a selector change. `step()` accepts and returns original
signed24 stereo sample words. Tables remain immutable and caller-owned.
No allocation, resource I/O, implicit host smoothing, guessed gain, Mix blend,
fallback model or sample-rate conversion occurs in processing. Callers supply
the original supported rate word and schedule controls at original vector joins.

## Differential evidence

The maintained `research/check_filterbank_xfade.py` reconstructs private loader
memory, loads the actual private lookup resources through the native loaders,
executes the original helper graph in OsTIrus's DSP56300 interpreter, and checks
the independently generated native controls and coefficient rows exactly.
It then compares the composed processor with original P596A1 audio nodes under
an explicit in-place cascade policy, retaining every channel/section history.

The final MMU-enabled run passes 82,432 control contexts: all 16,384 seven-bit
ShapeLeft/Slope pairs and 4,096 deterministic fractional contexts for each of
the four selectors at the 44.1 kHz rate-table context, plus 128 changing controls
per selector at 48 kHz. Results are 412,160 exact coefficient words, 85,952 exact
audio output words and 14,336 exact history words. Audio vectors cover sizes
2, 4, 16, 64, 128, changing coefficients, silence and independent deterministic
signed24 stereo inputs. Each checker process has one successful MMU mapping;
there are no DSP fault diagnostics or differing words. Component processes contain
one interpreter DSP; they are not two-DSP whole-instrument captures.

The native synthetic resource/lifecycle checks also pass ASan and UBSan.
Four Python tests check the private resource layout, changed anchors, shape
table arity and runtime argument swap, using artificial values only.

## Actual original audio controls

`comparison/ti2_filterbank_xfade_probe.py` supplies a separate whole-instrument
cohort. A freshly rebuilt, freshly calibrated original OsTIrus renderer executed
16 new TI2 renders at 48 kHz, block256,163,840 frames, note 65/velocity 100, entry
65,536 and release147,456. For every selector 5–8 at Frequency 45/Slope 32:

| Original contrast | Complete stereo arrays |
| --- | --- |
| Resonance 278: 0 versus 127 | Exactly equal, all four selectors |
| ShapeRight 280: 0 versus 127 | Exactly equal, all four selectors |
| ShapeLeft 279: 0 versus 127 | Different, all four selectors |

Every arm has two original MMU mappings, zero faults, exact initial and final
512-byte live program readbacks, finite nonsilent audio. Comparisons use full
unfitted arrays at offset0; no normalization, delay, gain or polarity fitting.
The renderer SHA is`257600152622a1e2443df9fd48faa87f1a76d62b8c2c7974701b909b10c5a1da`.
These establish those static nulls/positives in this cohort. They do not prove
general lifecycle behavior or native whole-instrument audio equivalence.

## Remaining integration qualification

Actual instantiated allocator buffer aliasing, live node retirement, original
vector admission, selector/bypass/program/reset history and original bus ingress
and egress remain integration work. The cascade differential explicitly supplies
in-place buffers; descriptor repetition alone is not proof of the live
allocator's aliasing policy. No observer trace or native full-instrument parity
is claimed. The processor adds no guessed float conversion to conceal that
boundary. Root owns Engine/effects/build and final bus integration.

## Receipts and cleanup

Unique firmware/resource/source/binary hashes, original build recipes, exact
component results, 16 audio-arm receipts, calibration and failed hypotheses are
retained privately under `private/ti2-completion-100/agent020/` and copied to
the coordinator. The first band-weight bound was too narrow; the resource's
slope gain and scale positions were initially interchanged for selectors 7/8;
an explicit cross-checkout header include needed correction. All were corrected
against original instructions, without fitting or relaxed equality thresholds.
Early sandbox component runs lacked MMU backing and are superseded by the
strict MMU-enabled final run.

DSP Lab workspaces removed every owned executable/object/seed/plan and every
calibration/render audio file. Only small private source recipes, lookup
resources and scalar receipts remain. No shared DSP files, Engine/Patch/effects,
build configuration, installed plugin, device or original library was modified.
No commits, pushes, installs or child investigators were created.
