# Feedback reverb admission and remaining level defects

This continuation fixes two omitted reverb consumers in the native engine.
It does **not** finish the clipping or near-inaudible-preset investigation.
LA BASS4FZ, Beam, BodyROX and other reported failures remain open. There is no
gain normalization, limiter, preset-name exception, changed resource format,
parameter addition or firmware execution in the production engine.

The source baseline is `da015123d3e9b770137a1b5746238d43a6b1eea6`.
The [scalar record](../validation/feedback-room-level-repair.json) identifies
the dirty source and binary hashes, original calibration/readback gates,
failed hypotheses, native tests and every preset result. DSP Lab is pinned to
`a5805e7b7645f9d62a6ecd4030991bab52bf9edf`.

## Implemented corrections

Static **Feedback 1 / Mode 2** previously selected portable reverb unless a
free-Predelay route was assigned. That fallback could ignore the authored
Feedback value entirely. Ordinary and Expanded paths now admit the recovered
Room/Feedback stream when their resource, rate and control-route requirements
hold. Expanded also passes the reconstructed raw Feedback value. Unsupported
receivers keep their existing processing; this is not unrestricted modulation
admission. The preceding [BloopChat free-Predelay correction](room-predelay-level-repair.md)
remains in this isolated source closure.

**Feedback 2 / Mode 3** has a different TI2 topology: it filters the current
mono send minus delayed feedback, then writes that result into both ring
positions. It must not use Feedback 1's filter-on-delayed-signal order.
The native stream retains the previous filter history and pending control
values so finalizing the full-rate stereo pair advances that filter once.

Admission checks the network's actual memory footprint, one-word stride,
bounded interpolation displacements, upcoming 32 cursor/head writes and
33-word predelay read strip. The original completes 32 predelay samples
before 32 network samples; blindly streaming that graph changes two room
geometries. Those counterexamples are retained. The current resource cohort
admits geometries 2/3 and declines 0/1 without using names or resource hashes.
Feedback 2 with declared reverb modulation remains on the existing path.
Active supported time/profile edits leave the qualified fixed-delay domain;
rejected edits stay on the fallback until explicit reset or another mode,
rather than alternating algorithms on consecutive samples. Resource replacement
clears the running/rejected-edit state.

## Whole-preset measurements

The standard recipe is unchanged: 48 kHz, block 256, 262,144 frames, notes
48/55/60 at velocity 100, on at 65,536 and off at 196,608, retained tempo,
stock Unison/ARP, all selected private resources, offset zero and no fitting.
The complete 256 EDM plus 44 eligible user-preset cohort is rerendered twice.
The comparison baseline already contains the preceding BloopChat fix, but
neither new Feedback correction. Original full-bank comparisons use the
retained validated regional PCM statistics, not newly captured bank waveforms.

| Preset | Full-buffer RMS error before | After | New short-capture rails |
| --- | ---: | ---: | ---: |
| 7th Sin QR | -9.369 dB | -1.738 dB | 0 |
| Sadness | -7.444 dB | -3.475 dB | 0 |
| Lift UXS | -4.562 dB | -4.397 dB | 0 |
| Public MS | -3.212 dB | -2.700 dB | 0 |
| People2 CC | -0.482 dB | +0.090 dB | 0 |
| Clap BB | -0.222 dB | +1.528 dB | 0 |
| D50MorphCC | +0.378 dB | +0.785 dB | 0 |

Eleven outputs change and 289 remain byte-identical. No occurrence increases
its short-capture near-rail count; the total remains **84,388**, not zero.
All regions and regressions are retained in the
[1,200-row CSV](../validation/feedback-room-level-repair-all-regions.csv).
Clap, D50Morph, Gr@ceWheel and KICK 01 do not improve in absolute level error.
The omitted authored consumer is corrected, while full-chain fidelity remains
separate from given-input kernel correctness.

Fresh original controls use stock, adjacent reverb mode and Feedback 0/127,
with all 512 initial/final program bytes checked, both MMU mappings, no emulator
faults and unchanged before/after calibration WAV hashes. Twenty-second stock
7th Sin improves from **9.957 to 1.475 dB below** the original, with no rails.
Twenty-second stock Sadness improves from **6.270 to 2.277 dB below**, also
without rails. Before correction both presets' native captures were identical
when Feedback changed to zero; the corrected consumers respond.

These are bounded stock improvements. Sadness at Feedback 127 still produces
3,606 native near-rail values versus 127 original values in the short capture.
BloopChat's prior long stock/wheel captures still expose 16/17 additional
values. Neither result is hidden by the short bank test.

## Clipping: phase, source and connected-stage findings

The recovered Room network passes 540 dense random vectors and 8,883,540 exact
word/state checks against the separately maintained recovered network graph.
The Feedback 2 join additionally passes all 128 raw free times, three color
settings, Feedback 0/127 and random retained rings: 1,536 admitted cases and
12,582,912 exact output samples, including per-vector complete ring checks.
An equal number of unsafe cases are declined. This does not prove whole-synth
or original bus equivalence.

Analog Boost's quiet-sine response also agrees closely with the original:
native-minus-original response errors are -0.00105 dB at note 48 and
+0.00006 dB at note 72, within the declared 0.05 dB response gate. Its kernel
or sample clock is not retuned based solely on the new clipping. The earlier
BloopChat stage observations locate first final rails at Character output,
but do not establish that Character itself is the defective stage.

LA BASS4FZ still has 41,332 short-capture near-rail values versus zero original.
Turning off sync leaves 41,342, and selecting only OSC1/OSC2 leaves 3,264/6,490.
The original responds substantially to sync while the native stock output is
nearly unchanged. A further complete phase/sync factorial verifies the same
problem under Phase 1/64/127; the original and native fixed-phase cancellation
patterns differ. No source or effect is disabled in production to mask this.

An additional low-level two-sine probe tests the connected phase hypothesis.
At Phase 1/mix 64, original steady RMS is -25.832 dBFS versus native -57.859;
at Phase 64 it is -40.558 versus native -25.657. Temporary native signed-phase
overlays remove the false cancellation at Phase 1/127, but incorrectly drive
Phase 64 to roughly -99.4 dBFS. Enabling the existing recovered base-pitch
profile does not restore the original residual. All original repeat WAVs and
512-control readbacks match; no delay, gain or waveform alignment is fitted.

The phase candidate is preserved as a reproducible private recipe, **not an
Engine change**. The recovered initializer's signed words do not by themselves
establish the generic DDS sample origin, coupled-source reset or pitch/drift
update history. This identifies a connected defect to resolve, rather than a
reason to discard the independently supported Feedback corrections or install
a blanket half-cycle adjustment.

## Verification and cleanup

Public static-Feedback carrier tests fail with unchanged Effects and pass with
the correction. The Feedback 2 admission assertion independently fails with
the pre-Feedback-2 Effects header. Actual-resource tests verify ordinary and
Expanded admission, safe/unsafe geometries, routing guards, pending odd-frame
copies, color/feedback edits, delay-edit rejection, reset, resource replacement,
tails and zero processing allocations. ASan/UBSan pass. The 173-variant effects
suite, bypass checks, 16 Expanded compositions, eight Cabinet compositions and
12 delay-stability cases pass. Interrupted setup and include-path failures are
retained separately; no failed audio observation is admitted.

Only scalar results, hashes, recipes and unique source changes are retained.
Per-case audio and temporary phase overlays are removed by DSP Lab workspaces.
The [cleanup receipt](../validation/feedback-room-level-repair-cleanup.json)
records removal of this continuation's binaries/environment and preservation
of original inputs, shared reference libraries and historical/release assets.
No main push, installation, wrapper-release qualification, device timing or
hardware listening acceptance is claimed.

## Main integration

The user-requested integration preserves public main `93952c54` and the
original research records above. The merged source passes nine native gates,
actual-resource reverb lifecycle and graph checks, ASan/UBSan, and all 18
retained suspect/control renderer recipes byte-for-byte. The
[main-integration record](../validation/feedback-room-main-merge.json) identifies
the tested merge and confirms artifact cleanup. This integration does not
resolve the listed clipping/phase defects or establish device qualification.
