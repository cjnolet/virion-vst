# EDM preset sonic-similarity investigation

All **256 distinct preset investigators completed**, frozen against source
`9671570957e871390c7636976e4809abb3c6ec75`. The coordinator is additional;
same-identity followups do not increase the count. Both the coordinator audit
and an independent root assignment/result-hash audit pass. The bounded numeric
provenance screen passes256/256: at least one nontrivial observation per report
matches its central measurement within the declared rounding tolerance. This
is not proof of every derived hypothesis. See the
[audited investigator index](edm-parity-256-investigators.json). Investigators
analyzed centrally measured audio; their reports do not represent256 additional
independent captures. Four available slots required a rolling queue.
Compact machine-readable outcomes are in
[the candidate summary](edm-parity-256-summary.json).
The later user-authorized merge onto current main has its own
[integration and qualification record](edm-parity-main-integration.md).
The seven `comparison/edm_*` campaign recipes and archived `CAMPAIGN.md` are
preserved with the candidate source. They require the private campaign/input
configuration and a separate frozen baseline checkout; the modified candidate
tree must not be mislabeled as a clean baseline. Original assets are not shipped.

## Implemented candidate and measured limits

The isolated candidate corrects four connected consumers:

- Legacy512-byte v9/v10 Ring always reads its original field38, independently
  of whether a particular DSP backend is enabled. Modern controls and exact
  original-source export retain their contracts.
- Ordinary imported Serial/Parallel Ring enters after oscillator-section
  volume; Split Ring stays silent. The dry Sub admission is preserved separately.
- Imported Mid EQ converts its stored carriers at the coefficient consumer,
  including gain modulation, with a gain-aware bandwidth and measured center.
- Imported shelves use a first-order control model. Cut gain moves the pole
  before digital conversion; native-authored generic EQ stays on its old path.

No Patch fields, parameter IDs, master/patch-gain compensation, per-preset
exceptions, limiters or dependency-pin changes were added. The built-in
original bank imports through the corrected mapping when selected. Previously
saved native presets retain their stored Ring value; reimporting the original
source is required to refresh a value that an older importer had mapped away.

The frozen three-note bank retains every result:

| Held-region measurement | Baseline | Revised candidate |
| --- | ---: | ---: |
| Median absolute level difference |8.560269dB|8.159416dB|
| Median spectral-magnitude error |14.871690dB|14.765607dB|
| Native near-rail presets |31|36|
| Native near-rail samples |28269|37860|

The level measure improves117 presets and worsens71;68 are unchanged.
Spectral counts are also117 improved/71 worse/68 unchanged; membership need
not be identical. Newly near-rail presets are Pensive KS, UltimateKS,
Brutal UXS, CXS JP900 and CXS SQ2. These are retained regressions, not hidden
by the aggregate. The superseded incorrect-cut prototype sometimes had a better
aggregate spectrum; its supported shape finding was retained while its cut law
was investigated and corrected.

BodyROX's held level difference changes−5.294→−4.350dB and spectral error
9.966→8.032dB, while native near-rail samples increase178→538 (reference294).
That is partial improvement with an unresolved clipping/source dependency.

## Control validation and cascading findings

The Mid prototype passes96/96 new core response conditions and7/8 additional
boundaries. Its low-frequency+8dB boundary at44.1k remains outside the unchanged
.15dB target, at about.3378dB. The revised shelf candidate passes all66 newly
declared independent core/boundary conditions, worst.149713dB. A fresh rerender
of the earlier160-condition shelf cohort passes149; all forty earlier cut
misses are resolved, while eleven strong-boost misses remain. Those160 are a
regression cohort after model revision, not additional independent validation.

Forty source-level headroom controls show that the original strong Low boost
changes by about.293dB when oscillator volume64 becomes48;48/32/16 then agree.
This demonstrates level dependence despite no output rails. It does not locate
the first nonlinear stage or justify an arbitrary correction to the linear EQ.

Matched factory interventions and same-investigator followups preserve two
particularly useful distinctions:

- **Heave HS:** the revised shelves still expose excessive level and clipping.
  EQ-flat retains+12.211dB held excess; all FX and effect routes disabled retain
  +10.838dB without clips. A substantial discrepancy precedes global FX.
  Saturation-Off also switches backend and worsens clipping, so it is not a
  clean stage-only bypass or evidence for a uniform gain fix.
- **Lift UXS:** removing all FX/effect routes brings held level difference to
  −.00438dB, but spectral error remains5.2166dB. Corrected shelf cuts improve
  its level while worsening spectrum versus the incorrect-cut prototype;
  distortion-Off retains that regression. EQ is the first demonstrated
  candidate divergence, with another FX/route dependency still unresolved.

The completed collaboration groups corroborating and null presets for Ring,
EQ/downstream processing, voice saturation/Filter1 admission, serial balance,
advanced source controls, sync/FM, ARP/matrix histories and FX tails/DC.
Groups overlap and do not establish one shared cause. Unsupported voice
saturation, source/routing and wet-FX differences remain investigation targets.
The stock software's allocation limitations are kept separate from singleton
gain evidence.

## Build and evidence status

The revised candidate passes the full native suite and an added Ring-routing
fixture covering documented selectors, Serial/Parallel/Split, resource fallback,
callback partitioning, available scalar/batched paths and render allocations.
Two inherited test assumptions were updated: legacy Ring mapping no longer
depends on backend admission, and imported TI EQ has its own coefficient
profile. Native-authored generic EQ checks remain exact. Synthetic-fixture
failures and their corrected setup are retained alongside actual regressions.

Final native/ARM32/ARM64 SDK wrapper qualification exits0. Full and compact
host suites each pass18/18 with no failures. Each retains three clipping
warnings; the compact profile additionally retains1724 unnamed reserved-slot
warnings. Actual-resource256-program snapshots/audio/state, Engine Thread,
rate/block/lifecycle, skin/filter and parameter checks pass. The measured
runtime headers and packaged eight-resource cohort match the sealed inputs.
Bindings remain605 native fields,451 editable fields and5727 internal/UI
definitions. Cross builds and desktop tests are separate from MPC sound,
deadline and listening acceptance. Clipping and full-preset regressions remain
open; build success is not sonic release acceptance. No device, main branch or
installation has changed during this campaign.

Local raw reports, per-case metrics, candidate source/binary hashes and original
diagnostics remain in the campaign checkout's `private/edm-parity-256/`.
`coordinator/final-manifest.json` indexes the256 reports and corroboration matrix;
`candidate-comparison-final.json` retains every bank outcome. The source patch
applies cleanly to the frozen baseline. Original resources, the protected F0
environment and historical releases/rollback are preserved; owned audio and
completed-run binaries/builds are removed after evidence is sealed.
Cleanup is verified:479.2MiB of measured build/cache artifacts and the temporary
v4 source worktree were removed. No new captured audio is retained. Original
reference recordings and input resources remain preserved outside that scratch.

## Reference and baseline

The input set has 256 verified source, canonical version-12 readback and audio
hashes. Each retained original log verifies two DSP memory mappings and zero
emulator faults; the unchanged reference binary has rate calibration at 44.1
and 48 kHz. These are calibrated stock OsTIrus/TI2 software recordings, not
physical TI2 captures. The stock software's cross-DSP voice-handover behavior
limits conclusions about polyphonic/Unison gain. Additional single-note controls
are required before changing allocation or source gain on that evidence.

All 256 current-source native renders completed with no missing, failed or
silent result. The fixture is three notes, MIDI48/55/60 at velocity100,
on24000/off168000, 288000 frames at48k, block256, using each preset's factory
tempo as the host BPM. Version4 filter resources and the other seven resources
are hashed. Audio comparisons use offset0 with no normalization, gain fitting,
alignment or phase fitting. Whole, attack, held and release results stay separate.

The initial median absolute whole-file level difference is7.659895dB and median
spectral-magnitude error13.801698dB. Native has31 near-rail presets/28269 samples;
reference has26/43722. Counts are neither a fidelity verdict nor a clipping fix:
individual differences, reference rails and stage nonlinearities remain visible.
No new capture audio is retained; DSP Lab workspaces remove each completed case.

## EQ control-response branch

Authored sequential sine-note controls independently reproduce a Mid EQ
bandwidth discrepancy. All512 post-load values and the original diagnostics
are verified per condition. At rawQ64, equivalent reference bandwidth depends
on gain: approximatelyQ1.258 at−8dB, Q.998 at−4dB, Q.629 at+4dB and Q.499 at+8dB.
These are exploratory transfer-identification results, separate from the raw
unfitted audio metrics; no claim of recovered instruction arithmetic follows.
The existing imported physical Q is about1.116 regardless of gain.

144 presets have non-flat imported mid-band gain. A correction therefore needs
bank-wide controls, not a gain boost for the initial quiet preset. Training
characterizes all128 rawQ settings at+4dB, rawfrequency84,48k. Its purpose is to
identify a static physical-Q mapping, not fit complete preset audio.

Before evaluating a candidate, the held-out control protocol is fixed:
rawQ0/32/51/64/96/127; gain raw32/48/96/112 (−8/−4/+8/+12dB); frequency
raw64/84/96; at44.1/48k. The diagnostic target is at most.15dB difference in
EQ-on/flat response at the declared probe notes for valid linear conditions.
This is a control-response target, not a universal sonic-parity threshold.
Retain raw audio metrics, invalid/nonlinear conditions and every target failure.
Native-authored physical EQ settings must retain their existing behavior.

The first held-out model passed69/72 conditions at48k and57/72 at44.1k;
all18 misses are retained. A source-pitch check excluded a version-upgrade
pitch confound. Longer-tone controls separately measured actual input pitch,
center frequency and bandwidth at nine centers and both rates. The follow-up
prototype therefore converts the existing EQ carriers at the TI-only effects
consumer, including matrix gain changes, instead of rewriting saved parameters.
It also keeps a separate native-authored path and coefficient cache profile.

Before running this revised prototype, the next independent response cohort is
rawQ8/44/79/118 × gain raw40/88/104 × frequency raw56/76/92/104 × both rates:
96 conditions plus each rate's flat null. Add rawfrequency0/127 at rawQ64,
gain raw32/96 as eight explicit boundary conditions. The same.15dB target
applies, and every boundary failure remains visible. This is a new validation
cohort; the original18 misses are not reclassified or removed.

Compare the full256 bank for separate Q and mid-frequency candidates and their
combination where supported. Keep flat-EQ nulls and actual native authored
controls. For worse presets, run EQ-flat × distortion-Off and routing/source
interventions with newly executed original readbacks. Diagnose the earliest
changed dependency. New clipping, different phase/state or nonlinear effects
are evidence to investigate, not grounds for hiding a supported correction
with gain, limiting, preset-name exceptions or relaxed acceptance gates.

## Shelf cascade protocol

The singleton factory interventions expose clipping and spectral differences
that remain with distortion disabled. Existing authored high-shelf responses
at rawfrequency0/32/64/96 fit a first-order shelf within .004dB, while the
native consumer uses a second-order shelf. This is a separate, exploratory
transfer identification; it does not establish the original coefficient law.

Characterize +4dB shelves first: high-frequency raw0/16/32/48/64/80/96/112/120/124/127
and low-frequency raw0/16/32/48/64/80/96/112/127, each against flat, at48k.
Retain the existing twelve sequential notes, readback, diagnostics, raw metrics
and workspace cleanup. Identify shape/frequency/gain dependence separately;
do not fit factory-preset output or change original thresholds. Any proposed
runtime correction requires a new held-out cohort at both supported rates,
native-authored nulls and renewed bank/cascade evaluation before acceptance.

Repeat the twenty training controls at44.1k, then freeze the candidate as a
gain-independent first-order pole per frequency control; test the observed
octave-based amplitude gain, exp2((expandedRawGain−64)/24). Interpolate log
effective bilinear pole frequency between training controls, without fitting
factory audio. Before examining new measurements, declare held-out high raw
frequency8/24/40/56/72/88/104/116/122/125/126 and low8/24/40/56/72/88/104/120/126,
each at gain raw32/88/112/127 and both rates:160 new non-flat conditions plus
two flat controls. Keep the .15dB response target and all failures. This model
remains a separate approximation until actual native coefficient, lifecycle
and affected-bank checks pass; source-level shape evidence alone is insufficient.

The first independent shelf model fails51/160 conditions: all40 cuts, plus
eleven strong-boost cases. Preserve it and its full results. Cut response remains
first-order, but its pole shifts with gain before the digital coefficient
conversion; simple signed linear blending with a fixed pole was an unsupported
assumption. Do not discard the separate first-order shape finding.

Strong low-shelf boost also departs from a linear model without output rails.
Test input headroom before fitting another frequency/gain law: source Oscillator
Volume raw64/48/32/16, each with its own flat baseline, low shelf frequency126
and high shelf frequency8, each at gain112/127, at both rates. These40 new
conditions distinguish a level-dependent internal stage from a static control
mapping error; they do not replace the original failed held-out conditions.

The headroom intervention changes the original strong low-shelf response by
about.293dB when source Volume64 becomes48;48/32/16 then agree. Native linear
response remains level independent. This establishes a level-dependent path,
not the precise first clipping stage, and does not justify fitting the linear
EQ to the high-input deviation. Output-rail absence alone was insufficient to
classify a probe as internally linear.

Keep the first shelf prototype frozen while testing a revised cut law separately:
move the effective analog pole by amplitude gain for High cuts, its reciprocal
for Low cuts, before digital conversion. This accounts for all forty previously
failed cut responses within.084dB in exploratory scalar prediction, not new
independent validation. Upper-frequency cuts must start from the unbounded
octave trajectory before the boost path approaches Nyquist. No gain fitting or
preset exceptions are introduced.

Before running the revised candidate, declare new independent core controls:
high frequency10/42/74/98 and low10/42/74/106, each at gain40/72/104 and both
rates (48 core conditions), plus high frequency0/112/127 × gain0/48/96 at
both rates (18 boundary conditions). The.15dB target is unchanged. Retain the
first prototype's51 failures and the strong-boost headroom limitation.

The revised candidate passes all66 newly declared shelf conditions. Its full
bank still contains regressions, including differences that the incorrect cut
law happened to mask. Keep the supported control correction and test actual
singleton factory interventions in presets227/164/141/177 (cut-related spectral
regressions),117 (opposite result),182 (positive-shelf quiet preset),200 (new
rails) and139 (upstream excess level). Compare frozen baseline, mid/Ring-v2,
shelves-v3 and shelves-v4 with all eight declared EQ/distortion/Ring/saturation/
FX-route interventions. No additional runtime change is chosen from those
scores without its own original controls.

## Scope

No main push, installation, device operation, CPU-speed claim or physical TI2
acceptance is part of the current experiment. Shared rendering, metrics,
workspaces and provenance use the pinned DSP Lab; local scripts contain the
Virion-specific recipe and interpretation. Preserve original assets and all
failed hypotheses; remove only owned scratch after saving scalar evidence.
