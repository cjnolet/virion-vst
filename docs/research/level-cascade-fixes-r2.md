# Continuing clipping and quiet-preset corrections

This is an **in-progress, isolated candidate**, based on `86c8168` with DSP Lab
runtime headers pinned to `7fdcc3e4ae6e773a8223a68c13a86b2e2f5671ad`.
It has not been merged, installed, or accepted as a complete headroom correction.
The original calibrated renderer and firmware hashes remain unchanged.

## Implemented and measured

* Curry and Chili Overdrive replace the normalized generic tanh fallback with
  their recovered graphs. Curry has Drive-dependent pre-emphasis, low/high-pass
  sections and the Mint curve. Chili has a bounded parabolic transfer and a
  fixed low-pass section. Their control design reuses the existing physical bus
  calibration; there is no preset-specific gain compensation.
* The compiled original lists place these overdrives, their dry/wet blend, and
  Mint before the part output high-pass. Virion previously put that high-pass
  before the nonlinear insert. This was a connected defect, not a reason to
  discard the recovered shapers.
* The earlier supported Cabinet admission and Light/Soft/Medium Patch Volume
  placement changes are integrated in this isolated candidate.
* Free-phase TI imports now select the recovered sum/pan/taper, independently
  of oscillator initial phase. Free phase initialization remains separate.
  Previously these imports divided by the number of Unison lanes. Saved native
  patches retaining the old flag are not silently migrated.
* New Rate/Bit Reducer selectors bypass their wet processor at exactly zero
  Drive. Their original Off/18/19 controls are byte-identical, and the corrected
  native controls are independently byte-identical. The active reducer
  algorithms are still missing; the zero endpoint is not their implementation.

## Overdrive evidence and limits

The raw original-Off-input prediction exposed an ordering failure: SNR fell to
13–27 dB under increasing Drive, including the existing Mint positive control.
These failed measurements are retained. A separately labelled diagnostic
inverts the known frozen output-high-pass response before the insert and
reapplies it afterward. It fits neither gain nor time.

All 54 steady regions (Mint/Curry/Chili, sine/pulse, Drive0/64/127,
Patch Volume64/100/127) then pass the declared SNR >=30 dB and absolute level
error <=0.1 dB gates. Observed SNR is42.21–64.89 dB and level error is at most
0.0671 dB. Attack and tail measures remain separate. This is a calibrated
component/order diagnostic, not an exact complete-engine or hardware match.

The first Curry prototype reversed the two shelving gains. That failed
waveform comparison is retained alongside the corrected operand order.
The six newer-reducer graph captures retain all validity gates too.

## Whole-patch acceptance remains open

The complete joint 300-patch screen uses the same eight-resource V8 cohort,
48 kHz/block256, the original three-note exercise and explicit stored tempo.
No optional Phaser or Analog Boost research resource is silently introduced.
Retained reference scalars are reused; this screen does not provide a fresh
full-patch spectral comparison.

| Measure | Frozen baseline | Joint candidate | Original |
| --- | ---: | ---: | ---: |
| Near-rail sample values |59,855|123,871|36,284|
| BASE06XM full RMS, dBFS |-24.36|-17.412|-17.341|
| Spacious1 full RMS, dBFS |-31.174|-19.686|-13.620|
| BoingyHS full RMS, dBFS |-49.722|-33.365|-24.031|
| TriChordQR full RMS, dBFS |-48.458|-35.686|-24.526|
| VerbPadBC full RMS, dBFS |-66.994|-59.342|-33.731|
| SkyObserve full RMS, dBFS |-53.841|-50.320|-24.112|

The free-phase mixer-only arm changes113 of300 outputs and reduces absolute
full-render level error in96. It increases rail samples to120,782, so improved
average levels do not establish release acceptance. Eight original controls
crossing phase0/1 with Unison1/2/4/6 support the additive level trend in both
phase modes. Allocation and phase differences remain measurable.

The largest additional rails involve ScreamAtt (new Bit Reducer19),
3RDRUMBLE (Sawtooth Fold17), and Pheonix (new Rate Reducer18). These still use
fallback algorithms. Pheonix's stored zero Drive does not establish an inactive
insert: its Arp Input assignment modulates Drive during playback. The newly
verified zero-Drive endpoint therefore does not resolve that patch.

## Quiet-preset causal branches

Reverb-off controls retain a27.91 dB full-render gap for SkyObserve and16.64 dB
for Spacious1. Removing Character and Filter Bank does not remove most of it.
Changing Unison to one reduces Spacious1's Character/Bank/Reverb-neutral deficit from14.61 to4.44 dB.
This supports investigating the mixer independently of wet effects.

For SkyObserve with Character/FilterBank/Reverb neutral and one lane
(Chorus and Delay still retained):

| Filter intervention | Native minus original full RMS |
| --- | ---: |
| Authored filters |-17.962 dB|
| Open Filter1 only |-13.809 dB|
| Open Filter2 only |-4.517 dB|
| Open both |-5.177 dB|

Its Analog2/Filter2 Low Pass interaction and live controls need further tracing;
these interventions also change the input to the retained wet processors.
They do not uniquely localize the defect to a voice filter.
An initial note misread Routing raw53=3 as Filter2 type; independent decoding
confirmed raw52=0 (Low Pass). No notch-based correction was made.
Opening both filters does not uniquely implicate Filter1. A subsequent fully neutralized
one-note60 isolation puts source1/grain5/openF1 within0.163 dB and
source2/formant7 with authored/open/no-keytrackF2 within0.737–0.889 dB.
The stock patch also has full-wet Chorus (raw104=127) and Pattern Delay18
(raw113=72), which require independent causal controls. VerbPad's reverb
explains much of its additional wet deficit; source/envelope/Cabinet errors
remain in the dry controls. Quiet tails are not grounds for amplifying attacks.

## Checks and reproducibility

Focused native effects, bypass, EQ, importer and TI mixer tests pass at this
checkpoint. New tests cover overdrive ordering, reset/stereo independence,
zero-Drive reducer nulls, native-authored separation and bank/serial Patch Volume.
The full native/SDK/ARM/device qualification is not complete.

Private recipes and scalar receipts are under
`private/level-cascade-fixes/`. All completed audio and temporary binaries were
removed using DSP Lab workspaces. The first mixer300 process hit its outer
200-second command limit after211 completed cells; those cells were retained,
and the remaining89 were measured in a separate batch. Exact owned timeout
scratch was removed with hashes retained. A fixture-only missing-bank test and
an incomplete paired-header build failure are retained, followed by corrected
runs. No failed measurement is relabelled as a pass.

## Later joint checkpoint: recovered Bit Reducer and free LFO clocks

The preceding table describes the first joint candidate, not the latest one.
The current isolated work also includes Soft Bounce13, Saffron22, Onion23,
Pepper24, and Mint's Tone-dependent post-filter. The comprehensive seven-model
component cohort has125 passing steady rows out of126. Pepper at pulse,
Volume127, Drive0 still fails (24.37 dB SNR, +0.403 dB level error); it remains a
blocking fidelity question, not a waived gate.

The LFO1/2 free clocks previously used the portable `.01*4000^(raw/127)`
carrier directly. Their original setters share the recovered clock helper:
twice the resource-backed Classic Chorus clock, capped at sampleRate/512.
Raw100/110/120/124/126/127 controls independently confirm that law at48k.
The correction preserves synced, envelope and continuous manual-rate policies;
keyfollow/rate-modulated extremes are not fully recovered.

New Bit Reducer19 had been routed through normalized tanh. Its recovered
fixed-word quantizer now uses the original paired mantissa/exponent gains,
Drive lookup and Quality-dependent fractional correction. Quality0/64/127,
Drive0/64/127, Volume64/100/127 and sine/pulse give54 passing Bit Reducer steady
rows (minimum SNR30.886 dB; maximum absolute level error0.0366 dB), plus54
passing Mint control rows. These are unfitted component predictions with the
separately declared known-output-highpass deembedding; they are not exact
complete-engine matches. Original h0/h64/h127 buffers are identical for each
of the three tested Drive settings: Bit Reducer ignores High Cut. Correcting
that additional scope defect gives18/18 passing reducer/Mint High Cut rows.

The importer also collapsed raw Quality0–127 into the unrelated native1–4
oversampling selector. Two appended, nonautomatable playback metadata fields
now preserve the original Quality, with value equality, dense/sparse preset
serialization, bounds and MPC state bindings. Existing indices are unchanged
(5852→5854 total definitions,531 native fields). Old native states without the
new metadata retain their previous policy: missing original Quality cannot be
uniquely reconstructed from four collapsed values. Reimport the original
SysEx/MIDI preset to recover that information. The existing four-choice native
Quality editor is not a replacement editor for the retained TI value.

A strict import/state equality check exposed a separate stale raw57 mirror:
the importer left `ti2FilterEnvelopeControls[3]` at its default while the loader
reconstructed it from `filterEnvelopeSlope`. Import now synchronizes that
mirror too. Both Engine filter-envelope readers already substitute the canonical
slope, so this is a state-consistency correction, not level compensation.
The300-patch R4 replay froze sources immediately before this mirror-only fix.

| Scalar replay measure | Frozen86 | Before Bit19 (R3) | Joint R4 | Original |
| --- | ---: | ---: | ---: | ---: |
| Near-rail sample values |59,855|109,365|85,931|36,284|
| Scream Att near-rail values |442|23,434|0|0|
| Scream Att RMS, dBFS |-12.453|-8.766|-26.206|-25.230|
| SkyObserve RMS, dBFS |-53.841|-37.466|-37.466|-24.112|
| VerbPadBC RMS, dBFS |-66.994|-59.342|-59.342|-33.731|

All300 cases are valid and the Bit19 addition changes only Scream Att and
Pacific KS in this corpus; every other R3/R4 native PCM hash is identical.
Pacific remains unclipped and is3.25 dB quieter than the original. R4 improves
absolute RMS error over frozen86 in131 cases, but total near-rail values remain
higher than frozen86. The whole candidate is still **not release accepted**.
PressureKS, CXS SQ2, Beatbox KS, 3RD RUMBLE and Pheonix remain major excess-rail
cases; the latter two still use unqualified Fold17 and active Rate Reducer18.
Do not infer a hardware or CPU improvement from these offline renders.

VerbPad's new one-lane module isolation narrows its remaining loss. With all
FX off, native/original RMS is−58.478/−52.149 dBFS (−6.329 dB gap). Keeping
only its authored reverb yields−69.327/−41.969 dBFS (−27.357 dB gap).
Character-only gives−4.488 dB and Distortion-only−7.391 dB gaps. Chorus-only,
Delay-only and Bank-only match the all-FX-off arm. The reverb fallback topology,
send/return and decay require further causal recovery; arbitrary amplification
would hide the difference. SkyObserve's corresponding dry one-lane gap is
−2.260 dB, Chorus-only−2.096, Delay-only−4.727 and Reverb-only−2.752 dB.
All original control readbacks and original repeat checks remain retained.

The latest effects and TI mixer tests pass with ASan/UBSan; importer sanitizer
initially exposed the mirror equality failure above. After the mirror fix,
production importer/all256, preset compatibility,531-field mutation checks,
MPC feature-state restoration and actual-resource all256 factory state/audio
checks pass. This is targeted native qualification, not a full all-target SDK
release or device qualification. All completed DSP Lab audio/build workspaces
were removed. Early compiler/fixture/sandbox failures and the failing Pepper
row remain recorded under the private campaign receipts.

The full300 scalar rows, including every regression, are retained in
[the R4 validation data](../validation/level-cascade-fixes-r4.json). A subsequent
Fold15/17 candidate replaces continuous gains with the original word-domain
exponential helper and quantizes the input. Its first pilot mistakenly halved
the setter's Drive word and failed the Soft Bounce positive control. Correcting
the domain restores Soft Bounce (50.5–50.9 dB SNR), but does not resolve the
high-Drive fold failures: Fold15 remains3.21 dB SNR and Fold17−3.54 dB SNR at
Drive127. These are retained isolated candidates; neither fold is enabled.
The precise input/output bridge remains a causal lead, not permission to fit
an amplitude correction to fold output.

## Continuing source/key-follow and reducer causality

An isolated new Rate Reducer18 prototype removes Pheonix and Droplet rails,
but remains unpromoted: its high-Drive waveform/level tests fail, including
phase-sensitive low-frequency alias output. Live original clock endpoints
are256 words lower than static loader-image values; using the live endpoints
corrects the observed hold-update intervals but does not waive the level gate.
The original and candidate time histories are not fitted or aligned.

The new quiet real-patch outputs were investigated with fresh original/native
distortion-off interventions, not dismissed as follow-ups. Native-minus-original
dry gaps are−5.446 dB (Pheonix),−6.841 (DigiForm),−16.049 (BloopChat) and
−2.341 (Droplet). The reducer prototype's wet gaps are−7.021,−7.029,−18.008 and
−6.264 dB respectively. Much of the first three deficits is already upstream;
Droplet also retains an additional reducer-dependent difference. These rows
remain separate from the supported Bit19 runtime correction.

A further source defect was independently recovered: poly free LFO key-follow
includes patch transpose. At rawRate100, playedNote60, KeyFollow52,
Transpose−12, the original clock is4.732296 Hz while the old native clock stays
6.210385 Hz. At Transpose+12 it is8.327540 Hz while native stays6.210376 Hz.
The setter/consumer use a one-third key coefficient and a half-octave gain grid,
whose actual words are not exactly a generated exponential. Both original DSPs
and the static source agree on the recovered25-node grid.

V4 envelope-resource support now carries that private grid separately, preserving
every previous envelope/velocity word. Eligible LFO1/2 per-note factors are
prepared outside rendering; old resources, Mono/envelope/sync/rate-modulated
or out-of-grid cases retain their existing policy. The first nine V4 original
clock controls agree within0.0038% relative error. Synthetic V4 parsing,
integer-transfer literals, old-resource fallback and early/late resource-load
checks pass under sanitizers. The frozen42-clock qualification passed all42 cases (maximum relative
frequency error0.003766%, gate0.01%). The separate300-patch V4 replay completed
with300valid rows:19 PCM outputs changed and aggregate rails changed
85,931→85,929. All individual regressions remain in
[the R5 scalar data](../validation/level-cascade-fixes-r5.json).
These results do not establish whole-candidate acceptance. The new private cohort changes only the envelope
resource, and retains symlinks to the seven unmodified originals.


## Rate Reducer clock start and remaining cascades (R6)

The Rate Reducer18 investigation found a clock-history error: its earlier
prototype advanced throughout silent native preroll. The original starts its
part effect processing with the signal. Starting the reducer clock at the first
nonzero input changes the sine pilot at Drive64 from3.76 to95.67 dB SNR and
at Drive127 from−3.11 to56.96 dB SNR. The latter level gap changes from−2.72
to+0.0050 dB. Changing note onset from65,536 to49,152 or98,304 frames preserves
the qualified result; all12 corresponding reducer/Mint wet rows pass.
High Cut0/64/127 produces identical original reducer output at each Drive;
all18 reducer/Mint High Cut rows pass the existing waveform/level gates.
No gain, phase, latency or normalization was fitted.

The runtime correction is restricted to48 kHz ordinary TI imports with valid
retained Quality metadata. Native-authored patches, old states missing that
metadata and unqualified rates keep their earlier fallback. Zero Drive is dry;
reset clears phase and captured/interpolated history. Initial silence does not
start the clock, but silence after it starts continues its history. This does
not prove every original live Drive/Quality or graph-rebuild transition.

The full component cohort has54 Rate18 and54 Mint rows. All54 Mint controls and
45 Rate18 rows pass SNR≥30 dB and absolute level gap≤0.1 dB. Nine pulse/maximum-
Drive rows fail at all three Quality and Volume settings. The original steady
outputs there are almost DC (−95.63 to−79.68 dBFS), and the remaining residual
is−94.78 to−78.89 dBFS. Their attack/tail comparisons are substantially better.
A separately declared exact signed-word high-pass observation also fails those
steady gates. Quantized high-pass fixed points, the existing floating bus bridge
and original state history remain a causal lead, not an established sole cause.
These failures remain in force; the component and whole candidate are not
release accepted. No quiet row was excluded or amplified to pass.

The first component invocation hit its outer200-second tool deadline after94
wet rows. Its full-cohort completion inadvertently repeated those94 because
the continuation selector tested the wrong receipt-status spelling. All94
repeated rows are exactly equal, including the failures; all108 completed wet
rows and the partial report remain retained. There is no selective replacement.
The300-patch replay instead completed230 rows before its outer deadline and
then only the70 unmeasured rows. Both interrupted runs' exact hash-identified
outer scratch workspaces were removed after process checks; cleanup receipts
are retained. Later completed DSP Lab workspaces self-remove normally.

The joint300-patch R6 screen has74,013 clipped samples, down from85,929 in R5.
Ten outputs change. Both Pheonix occurrences go from5,880 clipped samples to0;
Droplet goes from122 to0; Time KS492→466 and Tech UXS38→30. The frozen starting
baseline still has fewer rails (59,855); the original has36,284. All rows,
including remaining low levels, are in
[the R6 scalar data](../validation/level-cascade-fixes-r6.json).
Pheonix's remaining−7.02 dB gap and BloopChat's−17.93 dB gap are not solved.
The prior independent distortion-off controls are retained alongside them.

Fresh one-lane BloopChat controls locate a previously conflated cascade. With
all FX off it is only0.313 dB quieter in RMS than the original, but has5,142
clipped samples versus0. Reverb alone makes it13.060 dB quieter (native−31.128,
original−18.068 dBFS). Thus the earlier distortion-off level gap included a
reverb defect; it did not establish a16 dB dry-source deficit. Rectifying the
reducer does not repair that room/tail implementation. VerbPad's separately
measured large reverb deficit remains unresolved too.

Marbles CC's new single R5 rail is already present with all FX off. An isolated
native boundary observation locates it at frame81,063 (note-on65,536), with
right ingress1.005776 before the part output high-pass. Delay-only processing
increases this to five clipped samples, reaching1.058887 before the final
clamp. Opening Filter1 removes the stock rail; opening Filter2 does not.
The new LFO clock law is independently qualified; its changed transient exposes
an existing source/Filter1/voice-sum boundary difference. These observations do
not justify a limiter, preset exception or undoing the clock correction.

A further read-only static reverb trace recovers the executable half-rate room
core and its control setters. The original room graph includes decimation,
multiple coupled delay/diffuser stages and interpolated return processing;
the current four-comb/two-allpass fallback is not that topology. Its room table
alone is insufficient to establish a correct replacement. No approximate
resource-backed room implementation was blindly enabled.

Native effects, TI mix, preset compatibility,531-field mutation and MPC feature/
filter-state checks pass. All256 factory recalls with actual resources retain
persistent state and note-on PCM equivalence to the full-setter adapter path.
Added reducer tests cover silent preroll, reset, Quality/High Cut controls,
zero/silent channels, deferred Patch Volume and bank/direct rendering. ASan/
UBSan passes on the final input-sanitized source. All15 final guarded-source
full-patch outputs (all11 Rate18 occurrences plus4 controls) are byte-identical
to their frozen R6 outputs; no new full300 rerender is claimed for that final
guard-only edit. All completed owned audio/build workspaces and the interrupted
capture workspace have been removed; unique recipes remain private fixtures. Full SDK/ARM/device/listening qualification has not been performed;
no package was installed and no commit or push was requested in this task.


## Main integration

This investigation is integrated on top of public main `d4264a9`, preserving
its static effect consumers, routed oscillator-volume fixes, browser categories,
favorites and drag controls. Two original Quality metadata parameters append
after all5,885 existing parameters; no existing parameter ID moves.
The integrated map has531 native fields and5,887 definitions.

Integration testing exposed an overbroad LFO clock guard: enabling TI modulation
alone also admitted native-authored Hz controls. The recovered clock now requires
the existing imported pitch-control provenance. The imported-clock fixture sets
that provenance explicitly, and a separate authored-grid-endpoint check keeps
native Hz semantics unchanged. The newer routed-volume and assignable-LFO
regressions remain enabled. This narrows admission without removing the proven
TI import correction.

The frozen R4/R5/R6 reference measurements above belong to their declared
sources and resources; they are not a new300-patch fidelity measurement of the
combined current-main tree. Integration functional/state/browser results are
recorded in [the main integration checks](../validation/level-cascade-main-integration.json).
Known clipping/quietness gaps and all nine reducer fidelity failures remain
open. Publication on main is the user's requested integration, not a claim of
complete TI2 parity, hardware acceptance or a newly qualified release package.
Private resources and original firmware/audio remain excluded from publication.


## R7 continuation

The original room recovery, new current-main 300-preset screen, corrected quiet
patches and retained clipping cascades are recorded separately in
[level-cascade-fixes-r7.md](level-cascade-fixes-r7.md). Its V3 resource cohort is
explicit and has not been installed or qualified as a release.
