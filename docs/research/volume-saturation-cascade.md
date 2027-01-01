# Oscillator Volume and saturation control cascade

The production baseline for this investigation is
`2d37b5705e8335e630a694e38a746ac51b24e56e`, with DSP Lab runtime
`22502a639b0f92634b7be846572f1e33f7096d29`.

## Confirmed defects

The MPC preset library enables Expanded FX. Two ordinary voice-rendering
predicates excluded that profile from the existing Oscillator Volume
destination-22 consumer. Consequently the same imported modulation could act
on the wrong gain stage depending on the global effects profile. Removing
that exclusion restores the existing source-section control law; it does not
add compensation gain or change the modulation producer.

Correcting that routing exposes a second defect: saturation consumers can
continue using the static preset drive while the source section uses the
modulated control. Medium requires matching pre-filter drive and post gain.
The other digital modes also have drive-dependent consumers, including
Digital's internal drive pair, bit reduction, rate reduction and saturation
filter coefficients. A Medium-only correction therefore leaves a supported
cascading defect unresolved.

## Validation and limits

The maintained oscillator-volume regression checks independent static-control
equivalence under ordinary and Expanded FX profiles. Initial native engine,
filter and patch-update checks, plus address/undefined-behavior sanitizer
checks, pass for the routing and Medium correction. After generalized
integration, ten optimized tests pass on the actual working-tree source:
saturation, oscillator-volume modulation, engine, patch update, filter,
TI mix gain, section gain, paired filtering, Unison audio sharing and serial
filter balance. Saturation and oscillator-volume tests also pass under
address/undefined-behavior sanitizers. All owned test workspaces and binaries
were removed after retaining the results and source/dependency hashes.

A separate public-API diagnostic compares modulated raw volume 48 plus a
velocity-derived offset of 32 with independently authored raw volume 80.
It covers fifteen saturation selections, four filter routings, Unison 1/4/8,
one/two notes and both effects profiles: 720 comparisons. The Medium-only
candidate leaves 624 mismatches. The final generalized digital correction
passes all 720 comparisons under optimized and address/undefined-behavior
sanitized builds, including Rectifier. Static references, zero-offset controls
and observed public clock counters remain exact. Fractional laws, all integer
drive controls, 360 held mode/null/callback-partition transitions and eight
reset/reuse cases also pass. The final fixture uses authored synthetic tables
and requires no private resources. Rectifier's fractional control prefix was
separately checked against 33 original-firmware scalar executions, with exact
registers, bounded transfers, instruction/read journals and no audio execution.
These tests establish control-consumer invariants, not complete
original-instrument sonic parity.

The full-preset baseline uses all 256 EDM programs and 44 eligible sampled user
programs (seed 293100), current raw SysEx import, Expanded FX, shared filters,
default Classic Keyfollow and the current eleven-resource cohort. All 304
baseline captures, including four instrumentation preflights, passed their
validity gates. The digital correction then completed 344 native captures:
all 300 corrected presets, 39 conservative routing-only exposures and the
instrumentation controls. All frozen inputs passed the final rehash and every
case workspace was removed. Of 300 outputs, 286 remain byte-exact and 14 change;
there are no unexpected changes among the 261 conservative unaffected rows,
or from the digital consumer correction in the 16 active-saturation-Off rows.

The near-rail occurrence count remains 56 before and after the digital
correction, with no exactly silent output. Cream gains 1.190 dB full-window
RMS and 643 near-rail samples; Waver JS loses 10.576 dB. Both remain explicit
causal investigations requiring fresh original comparisons, rather than
compensation gain or automatic rejection. Near-rail counts describe output
samples and do not alone prove an internal arithmetic overflow. The float32
companion captures Engine output before PCM24 file conversion; it still
inherits any clipping inside the Engine and does not measure unlimited
internal headroom. The
[complete scalar report](../validation/volume-saturation-cascade.json) retains
all 300 outcomes, including regressions.

Source classification also identifies important independent outliers.
LA BASS4FZ, Beatbox KS and ElectricKS have saturation Off and no selected
destination-22 route; Shaven has static Hard saturation without that route.
The generalized correction should therefore leave these cases unchanged.
Frippz MH has a controller-dependent Soft-saturation route that need not be
active in a fixed-note stimulus. VerbPad BC has a selected destination with
zero authored depth and a substantial wet chain. Their authored levels,
filters and effects must be traced separately; their presence is not evidence
for adding a blanket output boost or discarding the routing correction.

Analog filter drive is a separate consumer and is not qualified by the
digital saturation comparisons. Its old coefficient path accepted an unsigned
static drive while the canonical Moog owner reads a current Q16 word. The
narrow correction propagates that fractional control into the existing
coefficient law and cache key. Independent checks cover 1,152 integer-control
combinations, 1,305 canonical Moog word comparisons and 192 public Engine
static-versus-modulated comparisons, plus fractional held-note, mode, reset,
partition and allocation controls. The maintained test uses authored tables
and no private resource arguments. Current full-preset qualification is
separate from that supplied-word proof.

The joint digital/Analog working-tree source passes eleven optimized tests
and three address/undefined-behavior sanitizer tests, including both new
maintained regressions. The actual Analog follow-on completes 100 captures
over 48 preset pairs plus instrumentation controls. All 48 baseline sides
reproduce the prior bank exactly; all 36 static/null controls remain exact.
Five latent occurrences change, with no added near-rail samples. These checks
validate native control propagation and bounds, not original live-writer or
whole-patch fidelity.

The conservative selection includes twelve Analog destination-22 occurrences,
including zero-authored-depth TekSlap BC, and 36 Analog presets with no selected
destination-22 route. Keeping the latter provides static/null controls.
Dormant Phaser settings with zero mix are expected dry and are not forcibly
enabled.

## Remaining original-reference differences

Fresh calibrated, repeated OsTIrus captures confirm that the severe outliers
persist independently of the control-law unit tests. LA BASS4FZ, Beatbox KS
and ElectricKS have no reference near-rail samples in the measured window,
while native output has 41,332, 15,921 and 11,084 respectively. Frippz MH,
VerbPad BC and Shaven remain approximately 17.62, 16.54 and 18.45 dB quieter
than their fresh references.

Routing-only measurements locate most of Cream's added rails and Waver's
level loss before the generalized digital consumer correction. This is not
grounds to discard a recovered scalar law or compensate output gain: the
original live modulation source, receiver coordinate, stage order and wet
chain need separate causal checks. Treble's fresh full-window deficit also
remains 14.17 dB, despite a smaller held-window error after the correction.
No complete-preset sonic-parity or resolved-clipping claim follows from the
native static-versus-modulated tests.

No limiter, normalization, preset exception, output-gain fitting, parameter
schema change or relaxed threshold is part of this correction. Native checks
do not establish MPC deadlines, hardware listening acceptance or resolution
of every quiet or clipped preset.


## Subsequent source and wet-chain localization

The assigned LFO1 Sample-and-Hold source feeding destination 22 had a
separate source-domain defect: its qualified original notification is half
scale and clears nine low publication bits. The correction is guarded by
source semantics (TI section, LFO1 assigned to Oscillator Volume, ordinary
Sample-and-Hold, no envelope/contour/fade), rather than a preset name.
Waver JS is the only stock program qualifying in this 300-program cohort.
The maintained actual-Engine regression fails before the correction and
passes afterward; public lifecycle/null controls and sanitizer checks pass.
Five original and three native captures retain the original route-Off
control exactly. Waver's full-window level error improves from -10.599 to
-8.407 dB, with spectral RMSE improving from 14.167 to 13.697 dB. This is a
partial correction; the remaining error is not compensated with output gain.

A separate practical-core intervention retains the authored source, Unison,
ARP, filters, saturation and volume while neutralizing a readback-verified
subset of wet effects and related routes. Flat EQ and the common output
high-pass remain, so this is not a physical bypass. Seven original and three
native captures pass the declared calibration/readback/replay checks.
Cream's full-window level gap falls from +10.061 to +2.177 dB and its native
near-rail sample count falls from 982 to zero. Frippz MH's gap falls from
-17.618 to -0.480 dB. These interventions locate dominant residual errors in
the removed wet-processing group; they do not identify one particular effect
or justify bypassing authored processing in production.

Triangle envelope LFO values are another independently recovered dependency.
The optional version-5 envelope resource and maintained native value law are
described in [the Triangle-envelope report](lfo-envelope-triangle-values.md).
They preserve earlier resource formats and existing clock/phase ownership.
Given-phase, notification, receiver and whole-bank validation remain distinct
claims; a corrected scalar law alone does not establish full-patch parity.
The current actual combined source passes seventeen optimized and four
address/undefined-behavior sanitizer tests, with its source hashes checked
before and after the run and all disposable test artifacts removed. The
follow-on receiver endpoint correction and full-bank replay are still under
qualification and are not represented by those earlier test results.


The fresh seven-call Treble comparison (five original, two native) completes
with exact original stock/repeat, all 512 control readbacks, calibration,
golden/MMU/fault checks and the prior native baseline anchor. The Triangle
correction reduces full-window level error from -14.170 to -4.297 dB, first
window from -21.266 to -7.617 dB, held window from -6.615 to -0.699 dB and tail
from -12.371 to -2.601 dB. Spectral magnitude RMSE improves in every window
(full 15.991 to 12.578 dB; held 11.614 to 7.905 dB), as does envelope RMSE.
No output clips. Waveform differences remain: full SNR worsens from -0.165
to -1.812 dB and held SNR from -0.779 to -2.598 dB; full correlation changes
from -0.001 to -0.120. These unfitted regressions remain in the scalar report.
The given-phase law is supported independently; the complete waveform,
source timing/history and wet-chain differences remain causal questions.
No post-render alignment, gain or phase fitting was applied. All temporary
capture files and workspaces were removed after retaining scalar evidence.


The final Triangle bank replay completes all 604 captures and all 300 paired
programs (256 EDM and 44 sampled user programs), reproducing every composite
baseline exactly. Fourteen outputs change and 286 remain byte-exact; all 279
declared unaffected controls remain exact. All 662 frozen inputs rehash and
all 302 case workspaces are removed. The number of presets with near-rail
samples stays at 56, while total near-rail samples increase from 124,137 to
143,441. Both Beam KS occurrences add 9,656 samples each; PressureKS adds
20 in each occurrence, while Modern and Osyth improve slightly. ED209 loses
6.160 dB full-window level and 11.530 dB in the held window. These are
retained causal investigations, not acceptable losses hidden by the aggregate
count. The given-phase correction remains supported independently. Fresh
reference tests are needed before assigning these full-chain changes to a
particular source clock or downstream consumer.


## Classic multi-tap Send admission

Imported Classic Delay modes 6–22 incorrectly used a linear crossfade while
modes 1–5 used the recovered Send curve. Original control/preamble source
identity establishes the shared Send ownership. The narrow correction gives
all positive Classic modes that Send path, retaining the existing modes 1–5
bandwidth policy. Tap patterns, feedback, histories, motion and timing are
unchanged. Tape keeps its separate law. A fresh-ring public regression fails
5,160 declared old cases and passes all 42,640 combinations after correction;
1,968 sanitizer boundary cases also pass. Unaffected output bit-pattern hashes
remain identical. The original common-prefix integer reduction is exactly
sample times dry-word divided by 2^23; its literal accumulator factor two is
not an extra 6 dB audio gain.

Fresh Frippz/Waver comparisons complete all eleven calls (seven original,
four native), including full control readbacks, original repeats, calibration,
golden/MMU checks and exact current native baseline anchors. Frippz's
full-window level deficit improves from 17.618 to 5.695 dB and Waver's from
8.407 to 1.145 dB; held deficits improve to 5.272 and 1.240 dB. Spectral
magnitude RMSE improves from 23.645 to 12.752 dB for Frippz and 13.697 to
7.743 dB for Waver, with no near-rail samples. Waveform SNR worsens in both
(full Frippz -0.042 to -0.930 dB; Waver -0.685 to -2.620 dB). Waver's tail
level and spectral errors worsen slightly and remain explicit. These partial
improvements do not establish full waveform or hardware parity. All temporary
capture workspaces were removed. Qualification of all actual multi-tap
programs and declared unaffected full-patch controls remains separate.


The Send follow-on completes 102 captures over all 25 actual Classic multi-tap
programs plus 24 deterministic Classic/Tape controls. The requested additional
Mode-Off controls do not exist in this 300-program population; no replacements
were invented. All 49 baseline anchors reproduce exactly. Candidate plain/raw
instrumentation and repeated primary controls pass. All 24 unaffected controls
and all six zero-Send multi-tap outputs remain byte-exact; the 19 nonzero-Send
outputs change. Every outcome is retained and all 51 workspaces are removed.

This correction exposes four newly railing programs: BsDo3Notes (1,521 samples),
ES Emotion (11), Yesman (339), and Opener3 BB (2,501). Total multi-tap near-rail
samples increase from 431 to 4,803, and preset occurrences from four to eight.
These are native before/after observations, not fresh original clipping
judgments. Opener3 BB provides a narrow next comparison: Delay is its only
active wet processor, while nonflat EQ, core filtering and Unison remain.
Original source review identifies a two-head mode-ratio graph rather than the
native parallel-tap-count interpretation; matched Delay-Off and graph-control
checks are required before changing wet processing or feedback. No compensating
normalization, limiter or preset-specific volume adjustment is applied.


## Main integration checkpoint

This research snapshot was integrated with newer main changes, preserving its
filter-cascade routing and native common-distortion matrix updates. Thirteen
affected native regressions, two address/undefined-behavior sanitizer checks,
and the actual four-bank VoiceWorkers Q16 frame regression pass against main's
DSP Lab runtime pin. The exact checkpoint and limits are recorded in
[the integration receipt](../validation/dsp-level-main-checkpoint.json).
Earlier reference measurements retain their original frozen sources and
resources; they were not regenerated for this merged source. Remaining
clipping, quiet patches and full-patch Phaser validation are still under
investigation. This checkpoint does not establish complete TI2 parity, ARM
qualification or MPC callback performance.
