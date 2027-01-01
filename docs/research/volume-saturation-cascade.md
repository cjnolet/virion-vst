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

## Arpeggiator-to-Phaser frequency receiver

The original Arp Input carrier is half the native bipolar carrier, and its
Phaser frequency receiver consumes signed Q16 deltas directly. Reconstructing
that delta through a normalized floating control can also round exact half-axis
ties incorrectly. The narrow correction transports the signed Q16 delta with
the same newest shared effect frame, adds the current UI base in the Phaser
receiver, and retains the existing integer-axis rounding. It adds no Patch or
UI parameters. Other sources, multiple frequency/depth writers and unsupported
resource/rate profiles retain their prior path.

The fresh twelve-call Cream study removes 982 near-rail samples, leaving zero,
and reduces full-window level gap from +10.061 to +3.140 dB; held gap improves
from +10.679 to +2.909 dB. Full spectral RMSE improves from 4.244 to 3.192 dB.
Route-Off is an exact null. First-window level and spectral error worsen, full
correlation decreases slightly, and residual DC remains. These outcomes are
retained; fractional coefficient consumption, event history and full waveform
parity are still open. Actual shared-worker frame, held-edit and bypass tests
pass, separately from CPU or hardware qualification.

A further matched twelve-call comparison changes only the Phaser Runtime
between complete current-source arms. Integer stock and Route-Off anchors
reproduce the preceding study exactly. Preserving the full frequency word
through the existing coefficient-prefix API slightly improves spectral RMSE
in every region: full 3.191848→3.184615 dB and held 3.965229→3.961833 dB.
Both arms have zero output near-rail samples. Full level gap worsens slightly
3.140480→3.144053 dB, held gap improves 2.908726→2.897790 dB, and tail gap
worsens 4.128815→4.160069 dB. Envelope and waveform regressions are retained.
Residual DC falls slightly but remains nonzero. The supplied-word consumer
correction is supported; original Arp notification lifetime and service
cadence remain separate causal targets. All twelve calls complete once,
all 107 frozen inputs rehash, and temporary audio and four owned renderers
are removed after sealing scalar evidence.

Follow-on word/state checks refute two proposed Cream explanations. Ordinary
native final note-off already retains the last Arp modulation publication,
matching the recovered original lifetime; the apparent empty-sequence clear
branch does not establish a reachable difference in this case. Both user
pattern compilers also merge Cream's disabled steps into preceding gaps.
At the explicitly supplied test clock, all thirteen effective Cream events
match the canonical packed gate/duration stream, and their low gate bits are
removed by source30's notification mask. An initial test assuming a final-off
clear fails and is retained, followed by corrected O2/sanitizer checks. No Arp
persistence or gate-bit correction is justified for Cream. Larger gate words
can affect other programs and are not declared globally irrelevant. Actual
Arp-to-receiver-to-Phaser service timing remains a separate observation task.

## Classic multi-tap bandwidth ownership and exposed topology defect

Tape Bandwidth was also incorrectly filtering Classic multi-tap ring inputs,
including a 20 Hz lowpass for raw value zero. The correction extends the
existing imported Classic bandwidth bypass from modes 1–5 to modes 1–22.
Classic Color, tap timing, feedback and Tape processing remain unchanged.
The public tail regression passes 736 cases with zero process allocations;
sanitizer checks pass. Changing only Tape Bandwidth leaves both the fresh
original Classic output and corrected native output exactly unchanged.

Opener3 BB's full-window level gap improves from -2.026 to -0.495 dB, and its
tail gap improves from -21.765 to -7.316 dB. This exposes a further defect:
native near-rail samples increase from 2,501 to 13,434, compared with 6,382 in
the original. Full spectral RMSE worsens from 6.551 to 9.127 dB despite the
large tail improvement. A separate Delay-Off comparison confirms that the
original itself clips and that native wet contribution was deficient. Nonflat
EQ, filtering and Unison remain in that intervention; it is not a core bypass.

Original source identifies two fractional heads on one shared mono ring with
subtractive feedback and record-forced musical timing. Native currently
interprets the mode ratios as counts of parallel taps on cross-coupled rings
and can use free timing when the record requires a clock. Those are separate
causal targets. Neither an arbitrary tap normalization nor an output gain cut
is justified by the new rail count. All failures and regressions remain in the
scalar record; these changes do not establish bank-wide sonic parity.

## Wavetable-index, raw-EQ and fixed-cutoff receiver cascades

Three separately proved Triangle-envelope consumers now use their original
units: wavetable index 73, raw EQ frequency 118 and nonlinear fixed LFO2 cutoff
depths54/55. The narrow guards and retained history limits are documented in
the Triangle-envelope report. A fresh matched31-call comparison uses the same
current bandwidth and Phaser implementations in both arms, changing only
those receivers. All eight native baseline bridges and six original conditions
match their preceding references exactly; repeats, all 512 readbacks, golden,
MMU/fault checks and all three expected null conditions pass. Both Beam preset
identities are retained even though their original raw programs are identical.

ED209's full level gap improves from -15.062847 to-9.770503 dB, and held gap
from -22.210445 to-12.279885 dB; neither stock arm clips. Spectral RMSE worsens
from 7.384829 to7.846439 dB full and 16.311626 to22.162166 dB held. With fixed
cutoff modulation disabled, the EQ correction improves level but exposes
5,545 native near-rail samples versus 4,068 before and zero in the original;
2,877 occur during held notes. With both receiver groups disabled, output is
exactly unchanged. This localizes a real connected source/filter/history
question rather than invalidating the independently proved receiver units.

Beam's index correction reduces near-rail samples from 10,308 to9,789 and
full level gap from +2.024835 to+1.981865 dB. Spectral error still worsens.
Disabling that route leaves 9,703 native near-rail samples versus zero original,
with an exact native null across the receiver correction. Most Beam clipping
therefore has a separate source/EQ/core cause. Every regression remains in the
scalar record. Original live LFO clock/service context and the independent
Beam chain require further causal qualification; no blanket level adjustment
or preset exception is introduced.

The actual combined tree passes eleven optimized and four sanitizer tests,
plus actual wrapper-source ArpQ16, default and resource-backed VoiceWorkers
checks. The first broader wrapper attempt lacked its temporary EDM bank and
failed before preset qualification; that failure is retained. Only the deferred
checks were run with the complete verified resource fixture. All temporary
test workspaces are removed. These are native functional checks, not complete
SDK host, hardware, listening or CPU qualification.

## Fresh complete reference level and headroom classification

The new original-only scan completes all 300 programs: 256 EDM and 44 eligible
sampled user programs. Its ten batches execute 340 accepted reference calls,
including fresh calibration, golden and first-program repeat checks per batch.
All initial/final 512-byte readbacks, two-MMU/fault checks and fixed audio
geometry pass. The earlier sandbox startup calibration failure remains separate
and invalid; it contributed no accepted preset result. All 310 temporary case
workspaces are removed and no reference audio is retained.

Across the full fixed passage, 28 original programs reach the same near-rail
threshold used for native measurements, totaling 33,356 samples. None is exactly
silent. Full-window original RMS spans -53.401 to -8.209 dBFS; this is a
description of these notes, velocity, timing and original presets, not a target
for equalizing their volume. First/held/tail statistics and band summaries for
every program are retained. These fresh original levels distinguish authored
headroom and quietness from native errors. Deleted reference audio cannot
support a new native waveform/SNR comparison; those require their own matched
captures. The current 300-preset native receiver comparison remains separate.

The native Float32 captures are taken after `Engine::writeOutput` clamps to
[-1,1] and before PCM24 quantization. Historical scalar keys named
`native_unclipped_float32` are therefore misleading compatibility labels;
they do not contain a pre-clamp stage tap. Their values and hashes are retained
unchanged with this correction. Output rail counts locate an observed boundary
and cannot identify the earliest internal clipping stage or measure its
overshoot. Stage-specific diagnosis requires a separately validated tap.

## Complete matched native receiver regression

The current-source regression completes all 612 captures: eight preceding
matched-study bridges, four raw/plain instrumentation checks and 300 paired
programs. It changes only the three receiver corrections between arms; both
arms already contain the same bandwidth and fractional Phaser corrections.
All 333 frozen inputs, 612 receipts, eight bridge anchors, two instrumentation
pairs and 310 absent-workspace receipts pass independent final checks.

Four preset entries change and 296 remain byte-exact. All 279 declared nulls
remain exact. There are no added stock-bank output rail or exact-silence
regressions. Total output near-rail samples fall from 157,955 to 156,917 across
the same 60 preset occurrences. Both Beam entries improve by 519 samples each.
ED209 improves in level as described above. MetlFunkBC's full level gap improves
from -7.95005 to -7.28753 dB, while its held gap worsens slightly
from -5.3980269 to -5.3993014 dB and tail from -6.9531555 to -6.9569244 dB.
Those regressions remain explicit.

Forty of the 60 remaining native near-rail entries have zero near-rail samples
in the separate original scan. Their complete source IDs and all 300 level/rail
rows are retained in the [scalar CSV](../validation/volume-level-headroom.csv).
Negative signed level differences are recorded without inventing a quietness
cutoff: 194 programs are lower than original in the full window and 249 in at
least one declared region. These are diagnostic observations, not a claim that
every negative difference is a bug. Complete native pair waveform/band metrics
are kept separate from the new original-only scalar context. ED209's matched
original spectral regressions remain unresolved and are not erased by this
successful native compatibility run.

## Delay timing diagnostic and next connected defects

A separate default-OFF given-clock prototype reuses the existing original
period resource. Nineteen calls complete with all readback, repeat, golden,
MMU, instrumentation and previous-bandwidth stock anchors intact. Original
Classic mode 13 ignores free-time raw 114 and responds to stored tempo; the
current native branch fails both controls. Supplying the proved period and
head ages restores both outcomes without changing the retained N-tap topology.

At 142 BPM, the level gap improves from -0.495 to -0.272 dB, but output rail
samples increase from 13,434 to 16,321 versus 6,382 original, and full spectral
RMSE worsens from 9.127 to 9.250 dB. At 80 BPM, full gap improves from -0.881
to +0.169 dB and the tail improves substantially, while rail samples rise to
18,218 versus 4,575 original. Every regression is retained. This supports the
clock semantics and points to the remaining two-head/shared-ring/subtractive
feedback and nonzero modulation-state differences. The prototype is not active
in the root runtime; no compensating gain or limiter is introduced.

## Severe-three EQ and Analog Boost localization

Thirty-five new calls compare stock, EQ gain-neutral, Analog Boost amount-zero
and combined controls for LA BASS4FZ, Beatbox KS and ElectricKS. Beatbox also
has a gain-writer-only diagnostic. All three stock original300 and native612
anchors, repeats, raw/plain checks, all512 readbacks, golden/MMU/fault checks,
62 frozen inputs and14 workspace-cleanup receipts pass. All thirteen original
conditions have zero output near-rail samples. These interventions are
diagnostics; no authored EQ or Analog Boost is disabled in production.

Native output rail counts for stock / EQ gain-neutral / AB amount-zero / both:

| Preset | Stock | EQ neutral | AB zero | Both |
| --- | ---: | ---: | ---: | ---: |
| LA BASS4FZ | 41,332 | 0 | 380 | 0 |
| Beatbox KS | 15,921 | 5,661 | 6,848 | 1 |
| ElectricKS | 11,084 | 86 | 0 | 0 |

The authored wet processors amplify the native rail problem, but removing
their gain does not explain Beatbox's core level difference. Its full-window
gap remains +11.128 dB with both neutralized, compared with +11.673 dB stock;
held gap remains +11.513 dB. Source/filter/envelope, note/voice behavior and
gain ownership therefore need separate localization. The output clamp is an
observation boundary, not an identified faulty internal stage.

Beatbox's EQ-neutral factor includes its configured mid-gain writer, while
retaining that slot's source, depth and frequency/Q legs. The separate
writer-only intervention is byte-exact to native stock, but changes the
original slightly. Actual source/cache/effective-EQ state has not been
observed, so this is not labeled a controller-default bug. All level, spectral,
envelope, null and factorial outcomes remain in the scalar report, including
regressions. A source-backed Beatbox note/admission and prepared-control census
is the next bounded diagnostic, with no compensating volume adjustment.


## Missing Patch Volume modulation consumer

Nineteen fresh matched calls validate a separate routing defect in Beatbox KS
and VerbPad BC. Original and current-native stocks reproduce their sealed
300-program anchors; repeats, plain/Float32 instrumentation, all 512 controls,
calibration, MMU and cleanup checks pass. All seven capture workspaces were
removed. The native Float32 boundary is still after the Engine output clamp.

Turning off only Beatbox's assigned LFO2 destination 1 raises original full/held
RMS by 0.452/0.365 dB, while native output remains byte-identical. Turning off its
controller destination 1 also changes only the original. Turning off both raises
original full/held RMS by 0.461/0.398 dB and introduces one original rail sample;
that regression is retained. Beatbox's original stock has zero rail samples
against 15,921 native, so this omitted volume action does not explain its
remaining approximately 11.67 dB full-window excess.

VerbPad's assigned-LFO2 OFF intervention raises original full/held RMS by
2.301/5.691 dB; native again remains byte-identical. Its other authored volume
writers are retained. Restoring the missing attenuation alone could expose
more of its separate approximately 16.54 dB native quietness deficit. This is
evidence to trace the connected source/volume chain, not grounds to discard
the supported routing correction or compensate with gain.

A separate actual-import-only census finds 52 of 300 programs with matrix
destination 1 and 13 with assigned LFO destination 1; 18 programs have a
controller-only graph supported by the retained-target helper. These counts
are configuration coverage, not proof of equal audible behavior across all
programs. The normal audio path currently bypasses that retained target; its
specialized LFO2 bridge excludes combined/direct assigned writers. The existing
canonical target and postmix owners are being evaluated for the missing join.
No route is disabled in production and no output gain or ramp is inferred
from these level differences. Full per-region results and hashes are retained
in the validation record.


## Beatbox note-history and Unison controls

A further 22 matched calls retain eight Beatbox conditions, with fresh original
stock/neutral anchors, repeats, plain/Float32 equality, complete control readback,
calibration and MMU checks. All nine capture workspaces were removed. These
are diagnostic interventions, with no production gain, mode or Unison change.

| Condition | Native minus original full RMS | Original / native rail samples |
| --- | ---: | ---: |
| Authored stock chord | +11.673 dB | 0 / 15,921 |
| EQ/AB-neutral chord | +11.128 dB | 0 / 1 |
| Neutral single note 60 | +11.389 dB | 0 / 46 |
| Neutral single note 48 | +11.198 dB | 0 / 2 |
| Neutral one-lane Unison chord | +11.956 dB | 0 / 0 |
| Neutral one-lane Unison single 60 | +11.989 dB | 0 / 0 |
| Neutral polyphonic chord | +9.486 dB | 2 / 910 |
| Neutral polyphonic single 60 | +11.396 dB | 0 / 46 |

The dominant excess survives one note and one synthesis lane. These results
refute mono chord summation or Unison normalization as the main explanation
for this preset. The approximately 12 dB difference is an observation, not a
gain prescription. The polyphonic intervention adds original and native rails;
those outcomes and all four measured regions remain in the validation record.
Source, filter, amplitude and post-effect boundaries require separate causal
checks. No source has been muted in production.


## ED209 observer neutrality

A separate 16-call qualification passes unchanged-audio and readback gates
for two original diagnostic sites and the corresponding native control hooks.
All original stock WAV hashes and native WAV/Float32/control anchors remain
exact. Both original DSPs report zero dropped records and restored diagnostic
instructions; both native arms capture 8,320 records with the same source
projection. Calibration, golden, MMU and cleanup checks pass.

This qualifies observation neutrality for the declared cohort. It does not
establish exact sample timing, correct physical voice ownership, or a new
ED209 sound correction. Actual voice/note/part and service joins are the next
causal analysis. Raw audio and capture workspaces were removed. The subsequent analysis retains
minimal private state witnesses; completed bulk traces and diagnostic binaries
were removed after their compact findings were reviewed.


## Beatbox Sine Fold fallback and independent residual

Fourteen matched calls establish another cause of Beatbox's excess level. The
EQ/Analog Boost-neutral condition still contains authored Distortion selector
15 (Sine Fold), Drive 36 and Mix 40. The current expanded original-insert path
does not admit that selector in LegacyDistortion and instead calls the generic
normalized tanh fallback. The separate ExtendedEffects sine-fold switch is
not the active branch for these captures.

Changing only original raw 328 from 40 to 0 produces opposite level responses:

| Condition | Original full RMS change | Native full RMS change | Remaining native minus original | Original / native rails |
| --- | ---: | ---: | ---: | ---: |
| Authored stock, Fold Mix OFF | +1.717 dB | -3.367 dB | +6.589 dB | 7 / 6,398 |
| EQ/AB-neutral, Fold Mix OFF | +1.317 dB | -3.706 dB | +6.105 dB | 0 / 1 |

The corresponding held gaps remain +7.004 and +6.629 dB. Thus the active
distortion path contributes roughly 5 dB of divergent behavior, alongside a
separate residual source/filter/amplifier/output mismatch. All stock and neutral
anchors, repeats, raw/control equality, original readbacks, calibration and MMU
checks pass; all five capture workspaces were removed. All regions, including
the original stock-OFF rail increase, remain in the validation record.

The maintained native common-word transfer already has separate exact
original-operand Beatbox evidence. Its graph controls, resource ownership,
Treble/Mix histories, input-word boundary and normal-renderer ordering still
need a qualified connection. An older incorrect source-path description and
failed fold prototypes are retained; no new waveshaper, fitted gain, or
production distortion bypass follows from this diagnostic.


## Beatbox source contributions after effect neutralization

Nineteen further matched calls retain the newly anchored EQ/AB-neutral, Fold
Mix-OFF baseline and six source-control interventions. Complete control
readbacks, original repeat, plain/Float32 equality, calibration and MMU checks
pass; all eight capture workspaces were removed. Authored filter, amplitude,
volume, mono and Unison settings stay fixed in this cohort.

| Intervention | Native minus original full / held RMS |
| --- | ---: |
| Baseline | +6.105 / +6.629 dB |
| Sub level OFF | +7.151 / +7.766 dB |
| Noise level OFF | +5.231 / +5.909 dB |
| OSC3 level OFF | +8.915 / +9.445 dB |
| All three auxiliary levels OFF | +10.375 / +11.139 dB |
| Auxiliary OFF, OSC1 mix endpoint | +10.900 / +11.380 dB |
| Auxiliary OFF, OSC2 mix endpoint | +9.379 / +10.543 dB |

Every original intervention has zero rail samples. Native has zero except
the baseline and OSC3-OFF cases, which each retain one. The main-oscillator
endpoints still include the authored filters and amplifier. These results do
not isolate oscillator amplitude or permit adding/subtracting correlated RMS
energies as gain coefficients. They direct the next check toward actual
filter controls/receivers and source-to-amplifier boundaries; auxiliary source
gain, normalization and production levels remain unchanged. All 28 measured
regions and regressions are in the validation record.


## Authored filter controls explain most of the main-source excess

A 14-call practical-near-open comparison changes fifteen explicit filter
controls/writers at the two already anchored oscillator endpoints. Source,
phase, amplitude, volume, mono and Unison controls stay fixed. The filters
remain serial LP12 stages; minimum envelope depth is one original LSB, so this
is not a physical bypass. All readback, original repeat, plain/Float32,
calibration, MMU, anchor and cleanup gates pass, with zero rails in every case.

| Endpoint | Authored-filter full / held level gap | Near-open full / held gap |
| --- | ---: | ---: |
| OSC1 | +10.900 / +11.380 dB | +1.436 / +1.415 dB |
| OSC2 | +9.379 / +10.543 dB | +1.538 / +1.629 dB |

For OSC1, original full RMS rises from -29.921 to -27.097 dBFS while native
falls from -19.021 to -25.661 dBFS. Thus the authored filter/control group
accounts for most of the previously observed main-source excess. A global
oscillator gain reduction would hide this dependence. The remaining endpoint
gaps and all sixteen regions are retained; receiver units, actual LFO source
domains, envelope amounts and linked-cutoff behavior require separate checks.
All five capture workspaces were removed. These settings remain diagnostic.


## ED209 source-to-receiver closure and envelope clock defect

Analysis of the existing captures separates the three admitted musical voices
from per-part/template service records on the DSPs. Pooling those template
records would produce incorrect timing conclusions. The running waveform
curve exactly matches the current V5 resource. All 884 musical given-phase
source values and their masked EQ118 notifications match the recovered word
law. All 875 consecutive captured phase updates, plus three initial marker
updates, match the canonical update using their actual service context.

The corrected native arm also matches all 2,496 given-source EQ118 values and
each of the two fixed cutoff-depth projections. This independently supports
keeping those receiver fixes despite ED209's remaining full-patch regressions.
The native source instead skips recovered Triangle-envelope rate preparation,
while the actual original rate descriptor is exactly reproducible from V5.
The original source has completed in the late window; native remains active.

A restricted free Triangle-envelope rate correction is being implemented
privately. It preserves the native per-sample phase cadence initially; exact
adaptive word rounding, first-marker behavior and publication scheduling are
separate limits. No rate or phase is fitted from output audio. After review,
eight bulk traces and five diagnostic executables were removed, totaling
33,479,062 bytes. Minimal scalar/state witnesses and replay sources remain.


## Native Saw resource capability integrated

The existing original Saw callback is now factored into a reusable native
given-phase value function, with an optional five-word inverse resource
extension. Envelope versions 1–5 retain their prior behavior. The actual root
passes six optimized and three ASan/UBSan component/Engine regressions, plus
the real static resource upgrade; test workspaces were removed. This provides
the source value needed for a correctly owned filter-modulation correction.
It does not yet enable a new clock, cutoff consumer or compensation gain.

The optional Saw API now also rejects inconsistent capability flags and out-of-range signed24 inverse words. Two optimized checks and one AddressSanitizer/UndefinedBehaviorSanitizer check passed on the actual root headers; their temporary workspace was removed. This is resource-admission hardening, with no additional audible source, target or clock activation. Historical bank results retain their original source hashes.

## Private filter-target trial: improvement and exposed clipping

A fixed 38-call comparison completed with 11 original and 27 native calls, calibration/golden checks, four exact stock repeats and three plain/raw checks. With the policy disabled, the new renderer exactly matches the protected baseline on all seven conditions. Both targetless near-open controls are exact nulls; all five affected conditions perform 10,721 target admissions with no guard fallbacks. All nine capture workspaces and their audio were removed.

| Beatbox condition | Baseline level gap | Candidate level gap | Baseline rail samples | Candidate rail samples |
| --- | ---: | ---: | ---: | ---: |
| Stock | +11.673 dB | +7.782 dB | 15,921 | 13 |
| EQ/AB neutral | +11.128 dB | +6.467 dB | 1 | 43 |
| Neutral, Fold Mix off | +6.105 dB | -1.626 dB | 1 | 43 |
| Oscillator 1, authored filters | +10.900 dB | +1.271 dB | 0 | 59 |
| Oscillator 2, authored filters | +9.379 dB | +0.041 dB | 0 | 0 |

Gaps compare full-window native output RMS against the fresh original, without fitted gain or alignment. Rail counts describe the post-Engine-clamp output boundary. The original has no rails in these conditions. Full-window spectral error improves in all five affected conditions, but all region-level spectral, envelope and waveform regressions remain in the validation record. Oscillator 1's new rails occur before the held region; this motivates a transient/filter-state investigation rather than discarding the supported target arithmetic.

This is a private single-Engine candidate using the existing native phase clock, not a recovered original scheduler or bank/worker qualification. It is not activated in the root engine. Remaining Fold15 transfer/order and source-clock differences remain separate causal branches.

## Private Triangle envelope-rate trial: retained mixed results

The fixed 70-call trial completed all 26 original and 44 native captures. All 21 baseline anchors, fresh original anchors, repeats, format bridges and final frozen hashes passed; temporary capture storage was removed. Nine declared null presets remain exact. Ten of twelve expected affected presets change; Smasher and D50MorphCC unexpectedly remain exact, so the original product gate stays failed pending source/consumer investigation.

PressureKS (both catalogue occurrences) reduces full-window native output rail samples from 1,564 to 333, while its RMS deficit grows from 5.781 to 7.245 dB. ED209 instead changes from zero to five rail samples, with RMS deficit increasing from 9.771 to 10.240 dB and spectral error increasing. MusicBoxPX reduces spectral error from 30.84 to 17.30 dB while becoming slightly quieter. All 84 region rows, including nulls and regressions, remain in the validation record. These results demonstrate why clipping and low average level need separate causal treatment.

The candidate remains isolated. A recovered rate descriptor and a continuous native phase bridge do not by themselves recover the original scheduler, initialization or publication ownership. No rate multiplier is fitted, no gain compensation is applied and the failed gate is not waived.

The subsequent source audit explains the two unchanged outputs: Smasher and D50MorphCC have no active fixed, assigned, Matrix, indirect-depth or portable route consuming their eligible LFO2. Their Soft destinations also do not consume it. Twelve helper-eligible presets therefore include ten audibly connected cases and two valid audio nulls. The original 70-call forecast and blocked product status remain unchanged; this is a separate causal resolution of that prediction.

A separate clock-unit audit found that earlier private commentary overstated the stereo-time proof. Paired X/Y memory words and the host's ESAI consumption ratio do not yet join the firmware output ring to absolute host-frame time. The private continuous-rate exponent assumes that join; it is not established by the exact rate-descriptor and phase-update arithmetic alone. No alternative factor is fitted or adopted. The rate candidate remains isolated while the ownership/clock contract is investigated.

A subsequent seven-call reference-only observation passes calibration, golden
audio, complete program readback, repeat, zero-drop and restored-instruction
checks. All three first-marker updates remain exactly 12,837. At the qualified
LFO return site, all 21,248 consecutive musical-voice transitions across the two
repeat captures advance the producer position by the preceding firmware batch.
The output interrupt's ring stride is also independently supported. Applying
the same producer-position equation at the earlier marker site fails 5,943
times; that cross-stage assumption is retained as a failed hypothesis. The
producer-to-output-ring transfer is still a separate missing link. These
observations do not select either proposed host-frame conversion or authorize
the private rate correction.

Six further reference calls pass all capture-validity checks. Transfer loop
counts, memory aliases and the expected stride agree with the observed words.
Each musical voice nevertheless has one early interval in each repeat where
the source advances by 64 units and the global output cursor does not advance.
That persistent lead and the dynamically generated transfer path prevent a
complete executing-clock proof. Every exceptional interval and its neighboring
observations remain in the compact findings; neither interval removal nor a
fitted multiplier is used. After review, five large word-witness files and two
owned observer executables were removed: 48,684,172 bytes. Small findings,
source, recipes and provenance remain; no rate correction is promoted.

## Boundary observations and the Punch branch

Four additional native captures exactly reproduce the previous raw/WAV/probe/policy output while observing all 262,144 frames and 5,590,902 stage records per capture, with zero drops and zero render allocations. Their capture workspaces were removed. The filter input stays within its actual approximately ±8 signed-word domain. The final output clamp has zero domain exceeds in all four captures.

In the neutral/no-Fold condition, correcting the target reduces pre-FX near-rail samples from 6,558 to 64 while final near-rails rise from 1 to 43. For isolated oscillator 1, pre-FX near-rails fall from 5,146 to 70 while final near-rails rise from zero to 59. This distinguishes the corrected earlier overload from the exposed later waveform peaks; a final rail count alone cannot measure the entire cascade.

At frame 65,645, oscillator 1's extra post-filter amplitude factor exactly matches the current native Punch estimate for raw164=98 at age109 of384 frames: gain1.3957539823. This proves which native formula produces that factor, not that the formula matches TI2. The later 43-rail branch is outside the Punch window. The original raw164 receiver and additive excitation consumer are being traced independently; no Punch bypass or compensation is applied.

Direct EQ/AB word-input taps are absent. The retained coefficient/control windows were triggered only by true observed domain exceeds, which did not occur at these instrumented boundaries; those windows are empty. Neither the first opaque clamp nor a coefficient-transition law is proven by this trace.

## Sine Fold transfer: full 300-preset compatibility and exposed quietness

The fixed 613-call study completed 604 native and nine original calls. All 300 disabled-candidate bridges reproduce the protected baseline; all 295 non-Type15 occurrences remain exact with the candidate enabled. Five fresh original captures, the repeat, format checks and 914 frozen inputs pass. All 303 case workspaces and the temporary resource workspace were removed. The cohort contains 256 EDM and 44 eligible user occurrences, with input/vocoder/empty/init exclusions inherited unchanged.

The recovered transfer runs at the existing native insertion point. Full-window output-limit sample counts in float32 change from 15,921 to zero for Beatbox, 9,856 to zero for each Clubing occurrence, and 225 to zero for Hymn; Funkyhat has zero in both arms. Across the bank, PCM24 near-rail samples fall from 156,915 to 121,059; float32 totals are separately 156,917 to 121,059. These are post-Engine-clamp sample proxies, not proofs of internal overflow or full TI2 parity. The original Clubing reference itself has 13 near-rail samples.

| Preset | Baseline full RMS gap | Transfer-only RMS gap | Baseline spectral error | Transfer-only spectral error |
| --- | ---: | ---: | ---: | ---: |
| Beatbox KS | +11.673 dB | +7.220 dB | 7.447 dB | 5.443 dB |
| Clubing KS (both occurrences) | +3.679 dB | -7.628 dB | 9.086 dB | 12.687 dB |
| FunkyhatBC | +2.425 dB | -7.216 dB | 6.903 dB | 8.141 dB |
| Hymn | +11.880 dB | -2.872 dB | 17.674 dB | 6.917 dB |

All four regions, quiet/silent classifications and every regression are retained. Original waveform/spectral comparisons are fresh for these five occurrences; the remaining original-bank levels are historical scalar context. The new PCM24 CSV records all 300 occurrences and four regions.

The candidate remains isolated. Correct given-input transfer does not prove the native MAIN input domain or routing order. Clubing and Funkyhat have flat authored EQ, so their new quietness cannot simply be attributed to missing positive EQ gain. The next controlled arm moves only Fold before EQ while retaining HP, Chorus and Patch Volume positions. The recovered full order and original/native input-domain correspondence remain separate causal questions; no gain compensation or blanket rejection follows from this mixed result.

The focused EQ-order arm subsequently completes twelve native captures with no
new original captures. All five transfer-only anchors, both plain/float bridges,
933 frozen inputs and temporary-workspace cleanup checks pass. Clubing's two
occurrences and Funkyhat remain exactly unchanged, including float32 output.
This rules out that order swap as the cause of their newly exposed quietness.
Hymn's full RMS increases from -28.629 to -27.242 dBFS without output-limit
samples. Beatbox increases from -14.686 to -14.212 dBFS but gains 5,934
output-limit samples, including 4,890 held. All four regions remain recorded;
there is no fresh original-relative waveform or spectral claim in this arm.

The recovered original output owner applies its composed Patch Volume after
the effects chain. The current native engine already defers volume for several
supported nonlinear inserts, but Type15 falls through that admission predicate.
This identifies a separate ordering question. The native reference level used
by its existing deferred path is an end-to-end sine calibration, not a recovered
absolute original input-bus coefficient. Neither that value nor an arbitrary
boost is substituted as proof of the missing bus-domain mapping. The supported
transfer and ordering candidates remain available while that cascade is traced.

## Independent cutoff-target trial

A separate single-note trial completes 26 calls: nine original and seventeen
native, covering No Age JS, Cut KS, Droplet, Disco KS and an unsupported-source
Beatbox control. Fresh disabled-candidate outputs exactly match the independent
baseline for all five cases. Original calibration, repeat, complete readbacks,
both plain/float bridges, 306 frozen inputs and six workspace cleanups pass.

The private target correction records actual successful publications rather
than treating an enabled flag or changed audio as evidence of admission.
No Age records 12,288 publications; its full RMS deficit changes from 9.568 to
9.525 dB while spectral error increases from 9.351 to 9.756 dB. Cut records
8,777 publications; its deficit increases from 6.301 to 6.652 dB while spectral
error improves from 6.851 to 5.829 dB. Neither develops output-limit samples.
Droplet and Disco record
17,600 and 8,461 publications respectively while remaining exact audio nulls
with their unchanged zero controller inputs. Unsupported Beatbox records a
guard rejection followed by explicit unknown-history rejections and also
remains exact. All four regions and the Cut regression are retained.

These single-note results qualify the private experiment's execution and
given-source joins, not a full-bank, worker or original scheduler replacement.
The large quietness deficits survive this correction and require separate
signal-chain investigation. Historical three-note levels are not substituted
for this newly measured single-note geometry. No default is changed.

## Clubing: confirmed missing velocity-to-Patch-Volume playback

Clubing routes TI Velocity to Patch Volume with authored depth +28. The native
retained-target adapter admits controller-slot sources but excludes this
velocity source, while the generic amplitude route is disabled for imported
Patch Volume controls. The recovered original supplier and the native matrix
supplier namespace use different numeric IDs; they are traced separately.

The twelve-call causal test changes only the destination of that one Clubing
leg to Off, preserving its velocity source, amount, every other program byte
and the external load/note schedule. Eight original and four native captures
complete with all calibration, golden, readback, stock/repeat, probe, 947-input
and cleanup gates passing. Both Funkyhat sham outputs remain exactly unchanged.

| Region | Original level reduction with the leg Off | Native stock versus leg Off |
| --- | ---: | --- |
| Full | 8.152 dB | Byte-identical |
| First | 7.693 dB | Byte-identical |
| Held | 8.271 dB | Byte-identical |
| Tail | 8.251 dB | Byte-identical |

With the leg Off, native full RMS differs from the original by +0.524 dB,
compared with -7.628 dB for the authored stock patch. This confirms a large
missing control contribution rather than a need for an arbitrary patch boost.
The canonical given-word calculation independently predicts a maximum target
and +8.303 dB coefficient ratio at velocity 100; it is not fitted to this audio.
Publication timing, ramp history, remaining waveform differences and the
clipping behavior of a complete native consumer still require their own
qualification. The recovered Fold transfer remains part of the joint fix.

## Funkyhat: opposing modulation errors expose a larger baseline deficit

A separate twelve-call factorial completes eight original and four native
captures. It changes only fixed LFO1 Filter Gain raw78 (114 to neutral64) and
the Arp Input destination49 leg raw350 (49 to Off), retaining that leg's source
and amount. All calibration, golden, stock/repeat, complete readback, 956 frozen
input and temporary-workspace checks pass. There are no output-limit samples
in any condition.

| Condition | Original full RMS | Native full RMS | Native minus original |
| --- | ---: | ---: | ---: |
| Authored stock | -39.693 dBFS | -46.909 dBFS | -7.216 dB |
| Fixed Filter Gain neutral | -23.297 dBFS | -48.111 dBFS | -24.814 dB |
| Arp destination49 Off | -44.781 dBFS | -46.768 dBFS | -1.988 dB |
| Both neutral | -22.377 dBFS | -47.990 dBFS | -25.613 dB |

The authored fixed control attenuates the original strongly, while the native
linear multiplier gives a small boost. Its Arp writer also has a different
effect. These errors partly cancel in the stock patch: correcting attenuation
alone could make native output quieter while exposing the independent
25.6 dB baseline deficit. All regions and spectral/waveform regressions remain
recorded. This is a reason to investigate the connected stages, not to reject
the original control law or compensate its output level.

Source tracing identifies the original fixed control as a nonlinear,
stateful pre-filter drive owner, distinct from the assigned Oscillator Volume
destination. The current source already places independent Ring and Noise
after oscillator-section gain, so a simple section-volume double attenuation
is not supported. Advanced wavetable Ring uses a different native fallback
from the qualified Classic Ring path. Its original source-word and caller
binding remain unproven; multiplying existing calibration factors or widening
that guard would not establish the missing mapping. No such gain change is
activated.


## Joint velocity-to-Patch-Volume and cutoff trial

The unchanged 36-call trial completes nine original and 27 native captures at
48 kHz, with one external note (60, velocity 100). Authored Unison and ARP
remain unchanged. It independently switches the private static velocity-to-Patch-
Volume endpoint and the independent retained cutoff target. All five disabled
outputs exactly reproduce the fresh Mode1 baseline; calibration, original
repeat, complete readbacks, plain/float bridges and input checks pass. All six
owned audio workspaces are removed.

| Preset | Baseline level error | Volume only | Cutoff only | Both |
| --- | ---: | ---: | ---: | ---: |
| Clubing KS | -7.465 dB | +0.838 dB | -7.465 dB | +0.838 dB |
| Cut KS | -6.301 dB | +0.493 dB | -6.652 dB | +0.142 dB |

Errors are native output RMS minus fresh original RMS over the full capture,
without fitting or normalization. Both corrected presets have zero final
near-rail samples. Clubing's measured post-ratio maximum is 0.9032, observed
before the final output clamp; that scalar stage observation is distinct from
the saved output float stream, which remains post-clamp.

The changes improve level and spectral error jointly relative to baseline,
but neither establishes waveform parity. Clubing's spectral magnitude RMSE
changes from 16.214 to 10.645 dB. Cut's changes from 6.851 to 4.953 dB with both
corrections. Cut's volume-only spectral result is better still (4.359 dB), while
its joint level error is smaller. This residual regression is retained rather
than treated as evidence that the independently supported cutoff target is
wrong. Relative to volume-only, the joint spectral result improves during the
held and tail regions but worsens over the full and initial regions; tail level
error worsens by 0.304 dB. Both corrections together improve all four regions
relative to the baseline. Funkyhat, Droplet and Beatbox remain exact required audio nulls across
the factorial; they are unresolved presets, not additional fixes.

The velocity profile is still private and disabled in normal playback. It is a
single-velocity coefficient-ratio diagnostic, not a qualified implementation of
the original composed part-volume words, publication timing or gain ramp.
Changing velocities, overlapping notes, ARP and shared-worker ownership must
be resolved before production integration. The scan finds 17 structurally
eligible non-ARP imports and two additional ARP cases; it does not claim that
all 19 are fixed. All 100 region/condition rows and both independent audit
streams are retained in the validation JSON. No new hardware, CPU, listening,
full-bank or host-state acceptance is claimed.


## Velocity target ownership with overlapping notes

A separate five-original-capture witness uses a canonical Sine patch, neutral
amplitude velocity, no ARP/Unison/effects, and an independently switched Velocity
→ Patch Volume route. It holds note60/velocity100, adds note66/velocity32, then
releases only note66 while note60 remains held. Original calibration/readbacks,
repeat, zero-depth nulls and the two route-Off depth states pass; all five audio
workspaces and held comparison PCM are removed.

The route's level contribution is +8.302742 dB during the first held note,
+3.553607 dB after the lower-velocity note is added, and still +3.553607 dB
after that newer note is released. This is bounded evidence for a common part
gain with retained velocity publication, rather than an independent per-voice
gain or continuous selection of the newest active voice. Worker-bank integration
must preserve that event order and release behavior.

The exact original composed-gain words, service epoch and interpolation-to-host
clock are not established by these endpoint measurements. The original word-ramp
verdict remains inconclusive; no ramp duration is selected by fitting, and this
witness alone does not enable the private endpoint in production.


## Funkyhat residual localized to the advanced Ring path

A twelve-call Ring/Noise factorial completes eight original and four native
captures at the earlier fixed-Filter-Gain/Arp-writer-neutral endpoint. It changes
only Ring and Noise levels, retaining the other source/filter/effect controls.
Calibration, full readbacks, stock/repeat anchors and all 964 frozen inputs pass;
all owned capture workspaces are removed.

| Condition | Original full RMS | Native full RMS | Native minus original |
| --- | ---: | ---: | ---: |
| Ring and Noise | -22.377 dBFS | -47.990 dBFS | -25.613 dB |
| Ring Off, Noise On | -49.111 dBFS | -48.936 dBFS | +0.175 dB |
| Ring On, Noise Off | -22.388 dBFS | -55.174 dBFS | -32.786 dB |
| Both Off | -120.628 dBFS | Exact silence | Undefined |

All output rail counts are zero. The severe residual is concentrated in the
advanced Ring path: its deficit remains approximately 32.4–32.9 dB across the
four regions, while Noise-only level differences stay within 0.6 dB. These are
controlled full-chain observations, not a license to multiply Ring by a fitted
constant. The original product operands, descriptor, gain record and input-word
domains must be authenticated before adapting the existing recovered product
and gain primitives. The small Noise level gap does not establish waveform
parity, and the valid near-silence case remains in the results.


## Restoring volume exposes three-note clipping in connected stages

The native safety screen completes 34 captures over all 17 eligible non-ARP
imports, using the existing three-note velocity100 recipe and the same private
volume endpoint. All 17 disabled captures exactly reproduce the prior Mode1
outputs. Every enabled capture records three accepted equal-velocity notes,
with no owner poisoning; release/tails remain included. The 1,229 inputs stay
unchanged and all 17 owned audio workspaces are independently verified removed.

Historical original scalar context is qualified for every case by exact program,
wire/raw controls, tempo, MIDI/events, geometry and reference binary/firmware
provenance. It is kept separate from fresh reference rendering and does not
supply a new waveform or spectral comparison.

Across this subset, near-rail samples increase from 691 to 13,115; the original
subset has 915. Nine occurrences worsen, including the duplicated Clubing entry.
This is a real safety regression, retained alongside the intended control fix.
For Clubing, three-note native full level error improves from -7.628 to +0.669 dB,
but output near-rails rise from zero to 346 per entry, versus 13 in the original.
Its observed pre-final-clamp post-volume peak is 1.162. AhJo has a held-region
crossing and level error worsens from +1.933 to +4.307 dB, disproving an onset-only
explanation. Seven region-wise absolute-level regressions remain in the report.

The clean one-note results remain valid within their own geometry. The larger
screen shows why restoring the missing authored control is insufficient for a
release: connected source/filter/FX peaks still need correction. The volume
candidate remains available while those stages are traced, with no blanket
limiter, compensating gain, authored-feature suppression or preset-specific
exception. All 68 region rows, original scalar context and counterexamples are
retained in the validation JSON; the candidate stays disabled in normal playback.


The subsequent original Ring observer stops after seven of its nine planned
calls because the expected gain-stage site receives zero hits. Completed
captures preserve exact control/PCM validity and observer restoration; frozen
inputs remain unchanged and owned workspaces are removed. Four product records
are available for bounded arithmetic/continuation analysis, but the final
product repeat and Ring-Off null remain unrun. The failed gain-path hypothesis
is retained, with no retry or runtime promotion. The actual generated
continuation must be traced before choosing a gain consumer.


A separate seven-original-capture continuation protocol passes all validity,
repeat, negative-control and cleanup gates. The captured generated continuation
contains an exact 36-word copy of the recovered gain routine, with actual product,
addend, destination and retained-history bindings. This explains the earlier
zero-hit gain probe: execution used a generated copy rather than the fixed
shared address. Four product records repeat exactly and the Ring/Noise-Off null
has no hits. The original product and gain composition is now bounded by actual
records; native oscillator-vector and complete-chain parity remain separate
qualification questions. No firmware words are published and no runtime
correction follows solely from matching the generated routine.


## Retained central note-volume implementation

The isolated [native candidate patch](velocity-patch-volume-owner-candidate.patch)
replaces the static experiment's poisoning policy with retained part-owned note
velocity. Accepted scalar, generated-ARP and parallel-bank starts publish once;
release preserves the last source. It uses the recovered matrix/lookup endpoint
and applies the relative coefficient after primary FX, without per-voice gain,
source-level fitting, Patch fields, automation parameters or QLinks.

Optimized and ASan/UBSan component tests each pass 84 checks with zero tracked
processing allocations. Eight unaffected baseline/candidate PCM captures remain
byte-identical. The resource-backed 300-import/setup census passes, with 17
velocity-volume graphs applied; that census renders zero frames. Functional
tests through the real MPC wrapper pass at O0 and O2 with one and four banks:
the direct note sequence has four primary notifications, and an independent
observer counts 23 generated ARP starts with exactly 23 primary notifications.
Earlier missing-resource fixture failures remain in the private evidence.

This patch targets the frozen Mode1 research closure and is not applied to the
shipping engine. Immediate event application is not proof of original ramp
history or timing; mono fallback remains a separately labeled native policy.
The nine exposed clipping cases and absolute gain placement still block default
activation. These results establish a bounded native implementation and wrapper
ownership contract, not complete TI2 sonic or hardware performance qualification.


## Native stages at the newly exposed rail crossings

Sixteen instrumented native captures cover eight representative affected/control
entries with volume correction disabled/enabled. Every capture exactly matches
its completed safety-screen PCM, float stream, probes and counters before stage
interpretation. All 1,496 inputs and eight workspace-cleanup checks pass.
[All 1,088 stage/region scalar rows](../validation/pv-clipping-stage16.csv) are
retained. These are actual native floating boundaries, not a reinterpretation of
the saved post-clamp output. Per-voice/filter values are not called clipping
merely for exceeding one; their domains remain distinct from output limits.

At Clubing's first output crossing, summed pre-static-gain magnitude is 8.1253,
FX ingress 0.9020, post-high-pass/flat-EQ 0.8486, post-Fold 0.3436, post-Analog-
Boost 0.3934, and post-volume-ratio 1.0231. The full-capture high-pass input does
cross its actual signed-word boundary elsewhere. Ultimate, with Punch zero,
has bounded EQ/high-pass/Analog Boost outputs before its relative volume factor
raises the output above one. AhJo's held crossing grows from FX ingress 0.1200
to post-EQ 0.2636, post-distortion 0.2536, post-time-effects 0.5580,
post-Analog-Boost 0.7654 and post-ratio 1.0060.

This implicates connected gain placement and stage domains rather than a single
Punch, EQ or Ring explanation. Existing deferred static gain is a post-insert
operation, not necessarily post-all-FX; it still precedes later time effects
and Analog Boost. A separate native input-unit/absolute-post-FX-volume placement
factorial is therefore being prepared. Its carrier calibration remains an
unproven native bus adapter until tested; no reference123 constant, limiter or
compensation boost is substituted as proof of original absolute bus behavior.


## Native word Ring correction and the retained Filter Gain cascade

The private original-word Ring consumer completes 22 matched calls (ten original,
twelve native). Disabled outputs reproduce prior anchors; Ring-Off, both-Off and
Classic controls remain exact nulls. Changed cases record 196,608 helper samples
with zero failures. All validity/cleanup checks pass and all output rail counts
remain zero. The consumer reuses recovered product rounding and the maintained
gain/add kernel, with actual Q23 inputs and the raw Ring-control coefficient;
no fitted level or Classic calibration multiplier is inserted.

Ring-only native RMS improves from -55.174 to -37.193 dBFS against original
-22.388 dBFS. Held spectral magnitude error improves from 32.427 to 14.576 dB.
The remaining 14.806 dB full-window deficit is a separate connected problem.
For authored Funkyhat, native RMS changes from -46.909 to -35.927 dBFS against
original -39.693 dBFS: it becomes 3.766 dB louder, while held spectral error
improves from 8.150 to 5.209 dB. Both outcomes are retained. The correction stays
available while the incorrect fixed Filter Gain/Arp-writer response is traced.
This is still a private static mono/U1/48 kHz consumer, not a general release.

## Absolute post-FX volume placement candidate

A separate native 36-capture factorial compares legacy/absolute placement with
the velocity correction independently disabled/enabled. All sixteen legacy
outputs exactly match completed stage captures before candidate interpretation.
With both corrections, the six previously clipping representatives have zero
final near-rails; Housemen and Wobble, the two already-clean controls, stay clean.
The two authored linear-transfer controls remain sample-exact with volume
modulation off and on. No limiter, preset exception or output normalization is
introduced.

Examples of old relative-volume versus absolute-placement near-rail counts are
Ultimate 8,630→0, Chief 1,374→0, Clubing 346→0, Champion 1,830→0,
Disco 192→0 and AhJo 37→0. Their signal levels and all 144 role/region rows
remain in the validation report. The inferred native ingress carrier is nearly
constant (0.2887328962–0.2887331746) across these controls, but that consistency
is not proof of the original absolute bus law.

Default activation remains blocked. Clubing's new peak is -5.459 dBFS and its
full level is -13.786 dBFS; reduced final clipping alone cannot establish better
crest shape or exclude increased internal limiting. Fresh original-relative
shape/spectral controls, the remaining eligible presets and broader joint
regression are required. Original high-pass ordering relative to Fold and
Chorus is also unresolved and must be corrected independently if its actual
emitted audio sequence confirms the source lead.


## Expanded placement cohort and the Cut KS quietness cascade

The follow-up completes all 68 native cells for the 17 velocity-volume-eligible
entries. All 34 legacy-output anchors and sixteen earlier instrumented-stage
bridges remain exact. No original or device run is added by this native screen;
the reference context is the verified historical three-note capture. Every owned
audio workspace is removed. All regional outcomes are retained in the validation
JSON, including both velocity-volume modes.

Absolute placement removes final near-rails in all nine newly clipping
occurrences, but three existing near-rail cases remain: Plugged (15), Pensive
(20) and Freaks (13). These counts use the existing near-rail metric and are not
all new Engine clamp events. Original Champion itself has 840 historical
near-rails, so original output is not assumed universally unclipped.

Cut KS reveals a separate quietness regression: full RMS falls from -18.382 to
-25.631 dBFS, a 7.249 dB loss. Source, AMP and summing stages stay exact; FX
ingress increases, while Type6's output peak stays at 0.0951145. This locates a
nonlinear dependency to investigate, rather than proving which original stage
is wrong. Internal high-pass limiting and EQ bounds also remain visible. The
candidate is preserved privately while its input units, actual Type6 controls,
transfer and original postmix context are recovered.

A source audit corrected an earlier hypothesis: the native 130-point Type6
shaper covers the reachable middle indices of the original 258-point resource.
Array length alone does not establish a defect. Actual live control words and
caller/input domains must be observed before changing the transfer or scale.
No fitted curve, output boost or per-preset compensation follows from this test.

## Original static-volume positive control

A separate Clubing experiment completes six original and four native captures
with velocity-to-volume disabled, changing only raw Patch Volume from 94 to
127. Calibration, full initial/final program readbacks and the original repeat
pass. The static lookup predicts a ratio of 2.6009729704589675; this differs
slightly from the saturated velocity-modulation target ratio.

Original held level increases 8.302730 dB. Old native placement increases
7.860773 dB, while the private late-placement candidate increases 8.302732 dB.
The original onset is not a perfectly scaled copy: its first-region increase
is 8.138628 dB. These results support held post-FX volume behavior, without
establishing original ramp timing or absolute bus units.

The candidate still has a substantially wrong attack crest. At raw94 the
original peak/crest are -7.731/17.522 dB, versus -15.483/9.636 dB for the
candidate. Full spectral-magnitude error improves, while held error worsens;
both remain in the report. Original postmix includes routing/master/live
coefficients and an explicit transfer scale. A bare Patch Volume coefficient
does not establish the final output gain, and missing Single performance
context must not be replaced with manufactured defaults.

## Filter Gain cascade: separating Ring from its downstream consumer

Nine source-authenticated original captures retain identical Ring inputs,
product, executing routine, gain record and coefficient at the observed visits
across raw78/Arp destination49 interventions. The downstream Filter Gain depth
changes. This keeps the supported Ring correction separate from the authored
Funkyhat level regression and directs the next correction toward the Filter
Gain consumer and its actual modulation source.

The first planned 45-call Filter Gain factorial stopped after twelve original
and ten native calls. All references and nine baseline bridges pass. The first
changed arm records zero calls to its required Saw-value path, so it fails the
nonvacuity check; the remaining 23 changed arms are unrun. Source inspection then identifies a valid structural null: both Filter Gain
writers were neutral, so native demand preparation correctly skipped the unused
LFO1. The experiment incorrectly required activity for that condition. This is
a test-expectation defect, not a sonic rejection or a reason to force unused DSP. All
owned workspaces and audio buffers are released. The next run requires the
path diagnosis and a newly frozen executable protocol, retaining this failure.


## Actual Cut KS waveshaper pre-input and controls

Six original captures pass fresh calibration/golden, full program readback and
reference diagnostics. Unobserved and both observed Cut outputs exactly match
the historical original capture. The single-site observer is restored, reports
zero drops, and repeats its semantic payload exactly. Two bounded records come
from the active core; the other core records no matching visit.

Actual two-channel, 64-word pre-input buffers and a stable mutable-wave epoch
are available. The actual control words support the native half-postgain in
this context, so that multiplier is not an established bug. The next component
check compares these live controls and the reachable waveform window against
the native implementation before any transfer replacement.

Post-vector, raw master input, complete SingleOwner, full output bus and
absolute native-to-original ingress units remain unavailable. A later postmix
experiment must observe the actual composition, selected route coefficients,
histories and visit epoch. Applying the original transfer's factor of eight
without those owners would not close the gain law. All owned capture/build
workspaces and the completed observer executable are removed; source, hashes,
small private word witnesses and reproducible recipes remain.


## Positive-first Filter Gain factorial

The corrected protocol completes twelve original and 24 changed native calls,
with all prior baseline anchors retained. All fifteen neutral arms remain
byte-exact in PCM and float output; every active arm executes its declared
consumer, and no arm reaches an output rail. Authored Funkyhat's level gap
changes from +3.766 to +3.579 dB with Saw VALUE alone; held spectral error
changes from 5.209 to 5.060 dB. The other two active cases also improve slightly.

The target-law arm has a different outcome: authored Funkyhat becomes 9.458 dB
too quiet, or 10.452 dB with the joint value/target arm. With Arp49 disabled,
its original +8.974 dB level excess becomes a 5.806 dB deficit; held spectral
error improves from 10.002 to 6.841 dB. All regional metrics are retained.
The given-word source/target law remains supported, while native phase, direct
application and control cadence are explicitly approximate. Original ramp and
source scheduling, upstream Ring operands and common postmix units remain
separate causal questions. The small Saw VALUE improvement can be qualified
independently; it is not tied to activating the unresolved target arm.

## Actual Type6 output and postmix context

Eight further original captures preserve the original PCM and complete program
readback with no observer drops or faults. Deterministic owner/ordinal/epoch
pairing matches all 256 observed Type6 output words to the existing recovered
word consumer: zero mismatches. Both actual mutable-wave epochs match the
native reachable waveform window, and the drive/output control tables match.
This rules out the suspected inner-transfer and half-postgain defects for
these observed Cut visits. Input adaptation, surrounding stages and gain
placement remain open.

The separate postmix-site captures authenticate the actual composed part
coefficient, route coefficient, histories and descriptor state. The resulting
steady lower-consumer gain is 1.8412094116210938, distinct from bare Patch
Volume. The corresponding baseline is derived by replacing only the Patch
Volume coordinate in the recovered composition with the original static raw
value. A new placement factorial will use that complete source-derived
calculation, without fitting gain or substituting master defaults. Literal
postmix input/output vectors failed their declared pointer-mode gate and remain
unavailable; these observations do not establish a full output-bus replay,
raw master input, original transition timing or native upstream-unit parity.


## Separable Saw-value Engine regression

The current-root candidate keeps the native phase, rate and completion owners,
and enables the recovered value law only for the first TI-imported untriggered
Saw envelope with the optional V6 resource. Any selected contour writer,
including dormant or zero-depth matrix/assigned routes, preserves the complete
legacy path. No Ring, target-law or placement experiment is activated.

The maintained authored-resource Engine regression reproduces the old neutral
Saw integer-value error. The candidate passes 61,695 checks in each optimized
and ASan/UBSan build, including nine fallback profiles, one/four Unison lanes,
unchanged phases, callback partitions, held edits, resource rejection/reset,
finite output and zero tracked processing allocations. All owned build/run
workspaces are removed. This supports a focused source correction, while the
full 300-preset screen and real-wrapper/resource lifecycle checks remain
required before integration. It is not a physical TI2 or MPC performance result.


## Full-composition Cut placement: a supported direction with remaining shape error

Eight native captures test the complete observed steady postmix calculation.
Both legacy Cut outputs exactly reproduce all prior PCM, float, control and
stage anchors before changed runs. With only the Patch Volume coordinate
replaced in the recovered producer, baseline effective gain is 0.8421907425
and the measured target effective gain is 1.8412094116. The candidate factors
native calibrated gain by the former at FX ingress and applies the latter
after the complete FX chain. All other observed context remains fixed.

Cut's held level error improves from +1.717738 to +0.137487 dB relative to the
original; all Cut outputs remain free of near-rails. This explains much of the
quietness cascade caused by channel-only placement, without fitting a level.
It is not a whole-patch match: held peak is still 6.750632 dB below the original,
crest is 4.5183 versus 11.4064 dB, and DC/spectral differences remain. The next
investigation follows actual post-shaper stages and postmix input addressing.
One concrete source question is that ordinary processing places Wave Shaper
before EQ, while Expanded processing currently places EQ before the shaper;
actual emitted original audio order is required before changing either path.

Linear velocity-volume-Off output remains float32 exact. With velocity-volume
On, the complete original composition has a slightly different integer ratio
than the channel-only law: 2.1862142609 versus 2.1862115427. The resulting
264,060 differing float32 samples and maximum absolute difference 1.01328e-6
remain reported. No epsilon, normalization or fitted gain hides the change.
All owned capture workspaces are removed. This remains an isolated steady
Cut-context candidate; original transition timing, edited gain/codec behavior,
other presets and wider joint acceptance are not established.


## Current-root 300-preset Saw screen

All 600 native calls complete without retry: 300 stock baselines reproduce the
historical PCM, float and full-probe anchors exactly before candidates begin.
All 267 outside-scope programs remain exact; 17 of 33 potential programs change.
The baseline resource-version bridge is therefore also verified across the
entire bank. All 1,200 regional rows, including every regression, are retained
in [the complete CSV](../validation/saw-value-300.csv). All temporary audio,
per-case workspaces and the active 600 MiB baseline cache are removed.

No additional program has near-rail output; the raw/PCM near-rail program count stays 60.
SimmFill's existing 797 near-rail samples remain unchanged. Funkyhat's full
absolute level error improves 0.199346 dB. The largest full level regression is
Terminated, worsening 0.293988 dB; its held band-profile error worsens 0.367136
dB. FmPrcKt2's level improves 0.019027 dB but held band-profile error worsens
0.315212 dB. Kill has a small level regression while its held band-profile
error improves 3.644619 dB. These are descriptive unfitted comparisons to the
retained original scalar/band context, not fresh original waveform scores.

The regressions have distinct causal leads. Terminated uses LFO1 source21 for
assigned amount and Patch Volume, as well as assigned pitch: source publication,
amount history and the unsupported volume owner need separate examination.
FmPrcKt2 has fixed pitch and Filter Gain without those notification routes;
its native Filter Gain still uses the incorrect boost law instead of the
recovered attenuation law. A notification-only fix must leave that case exact.
The supported Saw-value correction remains available while these connected
defects are investigated; this screen does not establish default acceptance.


## Saw notification units and lifetime: connected source correction

Source recovery confirms that main/assigned LFO1 notifications publish the
actual Saw B word after clearing nine low bits. The alias publishes saturated
B plus a quarter-scale offset, then applies the same mask. The native main
carrier uses Q22 and the alias Q23; fixed consumers must keep B/Q23. Changing
the shared fixed source value to compensate would therefore introduce another
bug. The candidate stores a word only after the exact value law actually ran,
and keeps unproven native fade publication on its legacy carrier.

The extended Engine regression demonstrates the previous value-only candidate
fails the independent notification-unit assertion. The corrected candidate
passes 67,783 checks in each optimized and ASan/UBSan build: masks/units,
completion zero, fallback/unused/writer transitions, panic, resource lifecycle,
phase/partition invariance and no processing allocations. Active resource
replacement is correctly rejected by the existing API; idle version changes
and malformed-resource rejection are separately tested. The initial fixture's
wrong active-replacement expectation is retained as a test defect, without
changing the DSP contract. All owned test workspaces are removed.

This is still a source/lifecycle correction awaiting matched audio tests and
joint acceptance. Original source cadence, amount ownership and the LFO-to-Patch-
Volume route remain distinct from its proven given-word publication behavior.



## Matched notification follow-through: a missing Patch Volume audio consumer

The focused notification pilot completes twelve original and sixteen native
captures once, preserving all original validity/readback/repeat gates and every
prior native anchor. Four strict nulls, including fixed-only FmPrcKt2 and the
Classic control, remain exact. Three positive conditions change without new
rails. Terminated's authored full-window level error worsens 0.817565 dB while
held spectral error improves 1.226546 dB. The alias tail regression remains in
the regional results. This supports investigating the connected consumer;
it does not qualify a whole-patch replacement.

The original authored Patch Volume leg raises full-window RMS from -17.540423
to -14.926547 dBFS: **ON minus OFF is +2.613876 dB**. Both native variants are
exact across this leg intervention. An earlier collector field calculated OFF
minus ON; its ambiguous labels led to a reversed verbal interpretation. The
endpoint measurements and original hashes remain unchanged, with an explicit
formula correction retained. The native notification/PV-Off RMS is close to
the original PV-Off RMS, but large native DC, peak and crest errors remain.

Source audit finds the missing connection: the standard Engine can calculate
a Patch Volume matrix target without a general audio consumer. The separate
Source24 candidate introduces a consumer, but must not multiply the same gain
again when other producer paths are connected. The original source21/29
handoff is not established by choosing the newest native voice.

Thirteen further original captures authenticate 11,949 source/route/target
joins per positive arm. Every observed retained target, published coordinate
and pending composed coefficient matches the existing integer receiver law.
Physical and PART source contexts are mixed; producer selection and cadence
remain open. Supplied-word receiver correctness is therefore separate from
implementing a whole-preset gain response.


## Type6 cascade: preserve the topology correction, trace the incoming bus

Actual original execution supports Type6 before enabled nonflat EQ, then null
Phaser and Chorus, then MAIN HP for the observed Cut context. The twelve-arm
native order/unit factorial preserves this correction. EQ-after-shaper plus
HP-after-Chorus restores held crest to 11.02577 dB versus 11.40640 dB original,
but is 4.5392 dB too loud. Adding the literal unit adapter instead makes it
7.36531 dB too quiet. Neither result justifies fitted gain or discarding the
supported routing correction.

Eight original EQ-boundary captures reproduce 256 output words and 104 state
words exactly with the recovered native kernel. The given fractional-control
Runtime receiver also reproduces all seven control cells and coefficients.
Observed held commonGain is a unity bypass. Resource-epoch identity remains a
stated condition, and native history/producer timing is not implied.

Six actual HP-source captures authenticate the relocated 32-word setup and
31-word loop against the source. Its observed control clamps to entry zero,
consistent with the native entry-zero DC-removing high-pass setting. No post-HP audio or arbitrary-epoch
identity is claimed. Two native input-audit arms have identical upstream
double bits at all 256 conversion points and exactly implement their declared
word adapters. Their difference from the original already exists before
Type6. These short unaligned windows are shorter than a note period, so RMS
or means cannot establish normalization or DC. Source/bus composition and
physical/PART ownership remain the next causal boundary.

All of these candidates remain isolated. The reference-backed source,
receiver and topology corrections are retained while their connected level
and clipping regressions are investigated. No blanket gain, limiter,
preset-name exception, tolerance change or production activation follows.


The source-only [Saw notification candidate](lfo-saw-notification-candidate.patch)
is reproducible against Engine hash `26bff22c`; it includes the value guard
and typed publication helper and requires the optional V6 resource. It is
unapplied. The separately adapted Source24 owner passes 84 checks in each
optimized/sanitized build; the 67,783-check notification lifecycle passes on
both its baseline and composed candidate in both builds. The known nine
clipping cascades still block activating the combined volume owner.


## Whole-bank notification correction: two clipping cascades remain active

All 600 native captures complete once: all 300 VALUE baselines exactly match
prior PCM, float and full-control anchors before changed captures start. All
267 outside-scope programs remain exact, as do the additional fixed-only
FmPrcKt2 and Classic controls. Stock Terminated exactly reproduces its matched
pilot. Eight programs change; all 1,200 regional outcomes are retained in the
[notification CSV](../validation/saw-notification-300.csv).

The clipped-program count stays 60, but this does **not** mean clipping is
unchanged: BASE 15 XM rises from 198 to 242 near-rail samples, all in the first
region. SimmFill rises from 797 to 1,042 full-window samples; held samples rise
from 258 to 749. Their extra peaks remain causal investigations. BASE's sole
changed notification consumer is assigned Filter 1 Cutoff. SimmFill routes the
notification back to its own LFO rate, changing subsequent phase and fixed
pitch. The first needs original cutoff-coordinate receiver verification; the
second needs the rate-owner and feedback clock distinguished from the proven
value/publication law. No output attenuation or preset exception is applied.

Kill's full level error improves 2.408506 dB while held band-profile error
worsens 4.018862 dB. Terminated's known missing-PV response remains. Hemmend,
BASE and TrebleB retain their smaller level regressions as well as all startup,
tail and spectral changes. There is no aggregate-score acceptance or deletion
of unfavorable regions. The source correction stays isolated pending the
connected receiver and clipping work. The 600 MiB active cache and every case
workspace are removed; frozen sources, hashes and scalar evidence remain.


Terminology correction: MAIN high-pass table entry zero is not a bypass. It
still removes DC. The separate distortion High Cut control at its 20 Hz
carrier is the bypass discussed earlier; the source observations and numeric
results have not changed.

## Digital MAIN high-pass ordering correction

The local working tree now applies the narrow, original-backed Digital
selector-5 correction under the imported Expanded FX profile. MAIN high-pass
runs once after Chorus, before the native Phaser boundary; the two earlier
high-pass locations are suppressed for that predicate. This changes no gain,
EQ/Phaser ordering, Patch fields, parameter IDs or schema. Other selectors and
ordinary/native-authored profiles keep their existing processing.

Thirty captures compare fifteen current26/V5 baseline anchors with fifteen
corrected renders. All baseline anchors reproduce historical PCM, float and
control probes; all four outside-predicate controls stay exact. Eleven Digital
programs change. Chief KS near-rail samples fall from 23 to zero, reducing
clipped programs in this bounded cohort from three to two, with none newly
clipped. BASE and SimmFill remain unchanged outside controls, not resolved
clipping cases. All sixty regional rows, including regressions, are in the
[Digital high-pass report](../validation/digital-highpass-order-30.csv).

Terminated's full-window absolute level error worsens by 4.8604 dB. The
separate notification176 pilot nevertheless removes its large DC component:
left/right means change from approximately -0.07763/-0.03383 to
-0.000521/-0.000121. That pilot is not the current26/V5 cohort. The supported
DC-removal correction remains while missing Patch Volume consumption and
incoming bus/inner-domain behavior are investigated. No compensating boost
is added. E-GUIT's held band-profile error improves by about 9.325 dB; this
does not establish full-patch parity.

The focused ordering regression passes 98,304 frames per build under O2 and
ASan/UBSan; pre-H and private H-off controls fail its ordering assertion.
Official ARM32 and ARM64 compile/link checks pass with no diagnostics.
The native suite completes in recorded prefix, unrun-tail and final-tail
partitions. Two stale fixtures are independently corrected: Rate Reducer 18
at 48 kHz already has native support, and default Light no longer uses the
old tanh transfer. Pre-H/H and sanitizer diagnostics verify both corrections.
The original 1e-14 comparison tolerance and >0.02 harmonic threshold remain;
the latter now explicitly tests the fallback it describes, while Light is
checked against its public native processor. All original failures, private
diagnostic mistakes and stack overflows remain recorded. No uninterrupted
single-command suite pass is claimed.

Wrapper qualification remains open: the full-view SDK host reports 198 state
comparisons plus a byte-identical re-save failure. Seventeen host tests pass;
later functional roles were initially unrun and are qualified separately.
No state gate is waived and no device, performance, release or complete
clipping/quietness claim follows.

A minimal pre-H wrapper rebuild reverses only this topology patch and
reproduces the reported state failure: seventeen host tests pass, with the
same 198-comparison count and the same five printed IDs/values. The other
193 values and actual chunk bytes are not available from the unmodified SDK
log. This isolates the reported failure from H without declaring state recall
qualified. A separate functional partition passes nine checks before a
partial-resource latency assertion stops it: that fixture retains native
Analog Boost, which independently requests 48 kHz processing, while the
assertion expects zero conversion latency based only on missing EQ and
oscillators. Both failures remain recorded.

The final eight original checks complete in an unchanged partition: seven
pass and one explicitly skips Linux ARM64 worker placement on this Mac.
All 256 factory persistent states, complete native patches and note-on audio
pass with the actual resource cohort, as do held wavetable edits, plots and
Engine Thread PCM/latency/lifecycle/health/overflow checks. Across the original
twenty wrapper roles the ledger is seventeen passes, two failures and one
platform skip. This is bounded functional evidence, not an all-green SDK,
hardware deadline or CPU result. All owned wrapper build/audio/resource
workspaces have been removed; original inputs and release/rollback packages
remain preserved.

The Saw notification, BASE cutoff receiver, Simm rate receiver and Source24
Patch Volume candidates remain isolated and unapplied. The runtime resource
closure is eleven files plus two unmodified preset MIDI banks, using V5; it
does not activate the optional V6 notification behavior. Owned H30 audio,
renderer, cache and workspaces have been removed after scalar evidence and
reproduction inputs were recorded.

## SimmFill: rate formula correction exposes shared-target ownership

Ten original captures now qualify the actual rate-target witness: two
calibrations, a golden control, stock startup/held observations with repeats,
and a separate depth-zero plain/observed null. Golden and stock original-bank
audio anchors, complete program readback, fault/MMU checks and observer
restoration pass. Observation leaves audio exact and both actual-word repeat
pairs match. Depth zero produces no notification records and exactly matches
its fresh plain control; it supplies no invented rate/coefficient evidence.

The startup aperture contains twenty records with nineteen exact
next-same-PART target joins; the held aperture has thirty-eight records and
thirty-seven exact joins. Both repeat exactly. Each window includes multiple
physical-source actors and four PART-context visits, all updating the same
retained rate-target chain. The first prestate and last incoming publication
remain unjoined. These are PRE-handler observations in actual 256-frame
callback apertures, not same-event post-handler or absolute phase captures.

Source tracing confirms that the rate receiver updates a common PART target
and coefficient, which subsequent source actors read while keeping their own
phase/basis. The experimental native rate correction instead retains its
target per voice. Its supplied-target word formula can therefore be correct
while its shared-history behavior is wrong. This is a connected ownership
defect exposed by the notification correction, not evidence to discard the
word law or attenuate SimmFill. A private shared-owner implementation must
also resolve multiple Engine/worker-bank ownership before promotion. Native
producer order, original phase/allocator timing and whole-patch clipping
remain separate qualification requirements. No rate candidate is activated
by this result.

The isolated shared-owner implementation replays all 58 supplied original
events, carrying its own computed history after one explicit prestate seed
per aperture. All 56 closed target/coefficient transitions match; the old
per-actor design breaks source-cache and retained-state continuity at
seventeen points each. The fixed component passes 512 optimized and 512
ASan/UBSan checks with no tracked allocations. A further cache defect is
retained and corrected: changing the supplied rate scale at an unchanged
target must invalidate both coefficient caches without resetting target
history. The old implementation fails that declared negative control;
resource-view epoch replacement has an explicit reset/fresh-owner check.
These component checks alone do not establish single-Engine audio fidelity,
original producer timing or multi-bank integration; no automatic promotion
or compensating gain follows.

### Shared-owner single-Engine audio factorial

The subsequent private factorial completes all 24 captures once, with six OFF
baselines before changed captures. Stock SimmFill, depth-zero and BASE reproduce
their historical 55fe audio/control anchors. Explicit native Unison 1 is a
deliberate stock-equivalent no-op control, not another unique preset; all four
arm bridges match audio, probes and native context exactly. Native Unison 4/8
are new authored controls with the original preset bytes retained. They make
no TI2 parity claim: this firmware-qualified importer clamps raw Unison 5/6/7
to six lanes, while native-authored patches support eight.

Factor A replaces the per-voice target with the shared PART owner. Factor B
requests existing per-lane LFO preparation **and also changes the existing
shared-Unison-filter admission**; it is not a pure state-copy intervention.
AB combines them. All six depth-zero/outside comparisons remain byte-exact.

For stock SimmFill, A and AB reduce full-window near-rail samples from 1,132
to 597 and held-region samples from 925 to 342. B alone stays byte-exact to
the baseline. Full/held absolute level errors improve by about 0.171/0.227 dB.
Full/held band-profile errors improve slightly, but the tail band-profile
error worsens from 16.348 to 16.558 dB. The original stock still has only
nineteen near-rail samples, so the preset is not resolved.

The authored four-voice stress control retains a regression: full-window
counts are 62,784 baseline, 64,611 A, 62,783 B and 64,301 AB. At eight voices
they are 151,846 baseline, 150,891 A, 151,846 B and 149,768 AB. A's eight-voice
held count nevertheless rises from 110,039 to 110,300. These overload/stress
outcomes are native comparisons, not differences from a matched TI2 patch.
Depth-zero remains at 977 full-window samples in every arm, demonstrating
substantial clipping outside this self-rate correction. BASE remains unchanged
at 212. All 96 regional rows, including AC RMS, DC, crest and the admitted
reference metrics, remain in the
[shared-rate report](../validation/shared-lfo-rate-native24.csv).

The first original actor is a PART context; the native first publication is
voice 0/note 48. Both begin at the authored raw-rate 42, then publish different
source words. This is not evidence for a different base initializer, and no
fitted source/phase offset is applied. Missing PART-normal production,
phase/service ordering and multi-bank ownership remain separate causal work.
The supported shared-history correction stays isolated while these are
investigated. No candidate is discarded solely for the four-voice regression,
and no worker/default promotion follows. All capture audio, the 12 MiB cache
and the owned renderer are removed after retaining scalar results and recipes.

A subsequent, additive identity check admits the actual depth-zero reference
scalars: every original/native program byte, the complete geometry/events,
calibration, firmware and plain/observed reference hashes match. This original
null has twelve near-rail samples in both full and held windows, versus native
977/679 in all four arms. Full/held RMS gaps are approximately +1.044/+0.873 dB.
This confirms a substantial feedback-independent mismatch. It does not justify
fitting gain. The [sixteen scalar rows](../validation/shared-lfo-rate-null-scalar.csv)
are separate from the frozen runtime comparison; no stock-reference bands,
waveform, SNR, AC RMS or crest reference is substituted for the null.

### Next connected defect: phase advances before the original value callback

Independent source audits confirm a concrete ordering mismatch. The original
ENV service computes and applies its increment, stores the updated saturated
phase, reloads/adds the source offset, then invokes the waveform callback.
The native exact Saw-envelope path samples/publishes first and advances
afterward. The first observed PART and physical rows reproduce their original
value/notification words at the supplied **post-update** phase. This does not
identify the previous phase, absolute service clock or native/original
initializer, and it does not justify fitting a phase offset.

An isolated factor C corrects that local order in a private candidate while
preserving the existing native update sites, advance count, rates and A/B
factors. Wrapped crossings must sample the effective saturated endpoint,
rather than the wrapped start-of-cycle peak. A separate census evaluates all
128 static contours with the existing qualified V6 helper: every endpoint
value and masked notification is zero. The proposed nonzero-terminal
quietness cause is therefore not demonstrated in this cohort. No new original
capture or firmware execution is needed for that census, and no phase-order
candidate is activated by the source result alone.


### Phase-order C: complete native contrast, residual causes retained

The private implementation passes 194,511 checks in each optimized and
ASan/UBSan run, including inherited checks, all 128 terminal crossings,
fallbacks, resource/reset behavior and allocation guards. The 52-capture
contrast completes once: all 26 C-OFF baselines reproduce the previous
24 audio/control anchors plus both outside controls before changed captures.
All declared nulls and positive sound-change checks pass. No new original,
device or performance measurement is involved.

The sound effect is small. Stock SimmFill full-window near-rail samples change
1,132 → 1,131; shared-owner A remains 597; BASE changes 212 → 210. Depth-zero
remains 977 full/679 held versus the matched original's 12/12. Four-lane
authored stress gains another 7–9 near-rail samples; eight-lane outcomes are
mixed. Shared-A tail band error also worsens slightly, 16.5585 → 16.5653 dB.
All regional scalar outcomes are retained in the
[phase-order report](../validation/saw-phase-order-native52.csv).

VerbPad BC and LA BASS4FZ remain exact C nulls. VerbPad's level gap is about
−1.02 dB at the start, −15.99 dB held and −35.20 dB in the tail (−16.54 dB
full-window). LA BASS has 41,332 near-rail samples versus original zero, with
+1.85 dB initial, +0.65 dB held and −7.80 dB tail level gaps. These changing
time profiles cannot be resolved by one uniform output gain. Expanded-path
Room admission is under separate investigation for the missing quiet tail;
this is a source-backed routing hypothesis, not a measured fix yet.

C stays private alongside A/B. The missing PART-normal producer, absolute
phase/service clock and authoritative cross-worker state remain unresolved.
No initializer, phase offset or compensating gain is fitted. All owned audio,
cache and the renderer executable were removed after saving the scalar evidence.


### Expanded Room admission: isolated implementation and unit checks

The expanded FX topology returns before the ordinary native Room branch. Its
separate reverb slot therefore still uses the portable approximation even when
the native Room resources and controls are eligible. A private correction
replaces only that slot, after Delay and before final Character, with the
already recovered native Room. It preserves unsupported-mode/rate/resource/
modulation/tempo fallbacks and leaves the ordinary Room block unchanged.

Optimized and ASan/UBSan candidate runs each pass 1,737,129 checks, including
all four Room types against the existing native runtime, send applied once,
Mix-zero tail continuation, bypass/reset, fallback and resource re-admission,
independent odd-frame copies and no process allocations. Ordinary and 17
unsupported authored cases retain all 4,186,112 compatibility bytes exactly in
each build. These are native component/integration checks, not new TI2 renders.

An additional ordinary smoothed-control comparison passes 786,442 checks
per role under optimized and sanitizer builds, with all 4,194,304 stream bytes
exact. It covers all four rooms through non-immediate Mix, tone/time, tempo,
bypass and type edits. The subsequent actual-preset contrast is reported below.
No live production header is changed by this private Room implementation,
and no full-bank, hardware or sonic-parity result is claimed. The disposable
unit workspace and executables were removed after retaining hashes and results.


### Actual Room contrast: missing tails restored, connected regressions open

All 24 native captures complete once. The twelve baseline outputs first match
their complete historical PCM/raw streams and all eighteen probe fields; only
then do twelve Room candidates run. Six cold-send/unsupported controls remain
exact, and six eligible presets change. All audio/cache workspaces and both
owned renderers are removed after saving the
[regional scalar report](../validation/expanded-room-24.csv). No original,
device or CPU measurement is added.

The corrected Room restores substantial missing tails. PlukSwl1's held level
gap improves from −25.615 to −1.625 dB and its tail from −37.829 to −2.726 dB.
PlukSwl2 improves from −18.447 to +1.460 dB held and from −21.907 to +0.075 dB
in the tail. DreamnPdBB's full-window gap improves from −0.627 to −0.061 dB;
its held and tail deficits remain.

The connected regressions are retained. VerbPad changes from −16.536 to
+4.655 dB full-window error, with +17.947 dB initial and +8.207 dB held errors.
ES Emotion's held error changes from −10.254 to +12.823 dB, while near-rail
samples decrease 144 → 126. CXS SQ2 increases 406 → 1,126 near-rail samples.
LA BASS, Beatbox, Electric and Chief remain exact controls.

Previously measured VerbPad LFO2→Patch Volume omission explains only part of
this cascade: disabling that writer in the original changes initial RMS by
just +0.268 dB, versus the new initial gap of +17.947 dB. It changes full/held/
tail by +2.301/+5.691/+1.010 dB. Missing volume modulation alone therefore
does not explain the new early reverb excess. Actual expanded Room ingress,
first-active predelay/history, routing and final volume ownership need separate
proof. A proposed full-postFX ratio intervention is a composed native diagnostic,
not an established original input-domain correction.

The [native source and regression-test patch](expanded-room-admission-candidate.patch)
is preserved unactivated while these connected causes are investigated. The
source-supported Room correction is not discarded for its aggregate outcome;
no gain compensation, limiter or preset-specific guard is introduced.


The initial-delay hypothesis is subsequently ruled out by source tracing:
the original allocation copies the current delay target into retained time
before initializing and entering the Room processor. Native cold target
initialization is consistent with that sequence. No zero-initialized ramp or
other startup compensation is introduced. Actual running/setter histories,
ingress and final volume ownership remain distinct observation questions.


### Joint Room × full-postFX ratio diagnostic

A private native factorial changes two things together: the existing reference-
123 ingress is selected, and the unchanged current-gain/reference ratio moves
from before the time effects to after complete Effects. It introduces no new
gain curve, writer or LFO admission. It is an input-plus-placement intervention,
not a pure final-multiply ablation or proof of the original absolute bus law.

Four optimized/sanitizer unit roles each pass 404,153 checks, including
linear-product arithmetic, one application of gain, smoothing cadence, Room
history, allocations and the existing supported LFO2 volume-owner null. All
sixteen actual captures then complete once; eight P-OFF outputs first exactly
reproduce both Room-OFF/ON historical audio/raw/full-probe anchors. All four
actual presets have that supported LFO2 owner disabled, so its positive null
evidence is unit-only, not supplied by these preset captures.

The intervention does not resolve VerbPad: with Room ON its initial level error
changes +17.947 → +16.891 dB, held +8.207 → +7.512 dB, and tail +3.300 →
+2.611 dB. ES Emotion worsens, including 126 → 190 near-rail samples. CXS SQ2
loses its 1,126 output near-rail samples but becomes 2.659 dB too quiet overall;
the Room-OFF CXS control also loses its 406 near-rails. Chief remains an exact
cross-Room null while this placement factor worsens its level deficit.

These findings retain a nonlinear boundary interaction without identifying
the original correct input scale or repairing the early Room excess. All
[64 regional outcomes](../validation/room-placement-16.csv) remain available;
no compensating gain, forced default or favorable exclusion follows. Both
owned binaries, audio and cache workspaces were removed. Separate original
Room-ingress and partial PRE-volume-descriptor observations are still being
prepared; the proposed native topology stays unactivated.


### Qualified original state observation and silent-preroll history

A smaller eight-call stock-preset pilot completes with both calibrations,
fresh plain captures and separate Room/volume-PRE observations. The rebuilt
full-readback golden is byte-identical to the original 300-preset reference;
both stock recordings and all initial/final program controls reproduce their
original anchors exactly. Each observed role preserves its plain audio exactly,
with zero faults, drops, overflows or unexpected contexts and restored NOPs.

The shared firmware routine uses distinct global volume and local effects
state blocks. The source-authenticated modern effects domain supplies 3,068
Room observations per preset; volume PRE supplies 3,068 separate global-domain
observations each. VerbPad's actual wet/dry words are 8,388,604 / 262,144 and
its target/retained delay is 768,000. CXS SQ2 supplies 3,284,825 / 8,388,607 and
5,266,272. Native metadata/component checks reproduce those send and target
words exactly in optimized and sanitizer builds. Changing these mappings is
not justified. The cold position's initial zero is also correctly replaced
from its destination by the original initializer.

Within the defined callback window, the first observed Room visit is at the
first note's callback frame 65,536 for both stocks. A separate native component
comparison finds that running 65,536 zero frames changes subsequent Room
audio, despite those zero frames producing zero output. With VerbPad controls,
44,392 of 48,000 authored comparison frames differ, first at frame 3,608 after
input begins, with a maximum difference of 1,195,217 Q23 words. CXS controls
first differ at 20,864, with 27,136 differing frames and maximum 30,354 words.
Both builds reproduce all findings exactly; no DSP algorithm is changed.

This identifies a testable history/lifetime interaction. It does not establish
a complete original activation law or authorize a fitted phase offset. A
Room-only hold through the known silent MIDI preroll is being prepared as a
controlled native intervention, while every other clock and gain remains
unchanged. The original pilot retained physical-vector hashes and first
nonzero witnesses, not bulk vectors; no input RMS is inferred from them. A
separate bounded physical-snapshot metrics capture is required for input-level
comparison. No Room or placement candidate is promoted by these observations.

### Severe clipping: placement removes output rails but leaves level errors

The same composed reference-123 ingress/full-postFX-ratio diagnostic is tested
on LA BASS4FZ, Beatbox KS and ElectricKS with the existing Room path unchanged.
All three baseline recordings first reproduce their historical WAV, raw stream
and eighteen probe fields exactly. All six captures complete once; every
actual supported LFO2 volume-owner flag is false. This remains a single-Engine
diagnostic, not a recovered absolute bus law or a pure final-multiply ablation.

| Preset | Baseline output near-rails | Candidate output near-rails | Baseline full level gap | Candidate full level gap |
| --- | ---: | ---: | ---: | ---: |
| LA BASS4FZ | 41,332 | 0 | +0.697 dB | −4.534 dB |
| Beatbox KS | 15,921 | 0 | +11.673 dB | +9.432 dB |
| ElectricKS | 11,084 | 0 | +0.980 dB | −2.061 dB |

Removing all 68,337 final near-rail samples does not resolve the sound. Beatbox
still differs by +0.915 dB initially, +9.781 dB held and +18.312 dB in the tail.
LA BASS instead becomes 4.043/4.466/5.549 dB quieter in those regions; Electric
becomes 2.701/1.759/6.410 dB quieter. The raw stream is captured after Engine's
clamp, so these counts do not establish internal headroom or removal of earlier
nonlinear clipping. All regional level, DC, peak, silence and paired spectral
outcomes remain in the [six-capture report](../validation/severe-static-placement-6.csv).
The renderer, audio and caches have been removed; the candidate stays separate.

### Original Room physical snapshots and read-position recurrence

Two further declared stock reference captures preserve both known WAV hashes,
all initial/final program controls, observer transparency and mandatory trace
gates, with two MMU mappings and no emulator faults. The unchanged observer's
previous endpoint calibrations and CLI checks are reused explicitly. These
captures retain scalar statistics of physical Room mono/left/right storage,
not a reconstructed consumed stream or a sample-aligned native/reference pair.
The preroll has no observed records and therefore no measured silence metric.

VerbPad's physical wet-mono storage RMS is −32.798/−102.526/−120.278 dBFS
over the coarse first/held/tail observation apertures. Its physical dry buffers
are −62.901/−132.065/−145.383 dBFS. CXS's wet-mono values are
−19.021/−22.149/−43.607 dBFS. CXS dry storage includes negative endpoint
observations, while its wet-mono storage does not. These are word-boundary
observations, not proof of an internal clipping location or an absolute native
input-scale correction. Native ingress and state history remain distinct
questions. No blanket gain or table retuning follows.

A separate source audit authenticates the observed Room field as its wrapped
modulation/read-position accumulator. Its recurrence matches all 3,068 existing
records per preset, including nine wraps, and agrees with native geometry
updates. It is not an activation clock or evidence for fitting native phase.
Both reference workspaces, vectors, audio, traces and the owned observer binary
are removed after retaining scalar reports and provenance.

### Incoming-note Room hold: large overshoot remains

The controlled native intervention now completes all twelve captures: six
baseline recordings first reproduce all historical Room-admission WAV/raw and
eighteen probe fields, then six recordings hold only cold native Room through
zero input until the first actual validated incoming positive note event.
Every other effect, control and LFO clock continues. This is an incoming-note
intervention, not proof of the original accepted/generated-ARP activation law.

All four eligible presets skip exactly 65,536 zero-input Room frames; no held
input is nonzero. Chief's cold zero send and Crash's unsupported mode remain
exact nulls. VerbPad's first-region gap changes only +17.947 → +17.745 dB,
held +8.207 → +8.288 dB and tail +3.300 → +3.387 dB. ES Emotion's held gap
changes +12.823 → +12.170 dB, with 126 → 123 near-rail samples. CXS changes
1,126 → 1,073 near-rails while its tail error worsens +2.616 → +3.096 dB.
PlukSwl1's held gap changes −1.625 → −1.499 dB and tail −2.726 → −2.768 dB.

Silent history affects sound but does not explain the large onset excess.
No activation fix, phase offset or Room default is promoted. All
[regional and paired spectral results](../validation/room-cold-history-12.csv)
remain retained; the owned renderer, caches and case workspaces are removed.
The investigation now separates upstream Room input from wet-return processing
and final level ownership.

The configured-control comparison subsequently closes another branch. Both
actual stock imports reproduce all three original observed Room color-filter
words and both observed feedback/damping builder inputs exactly. Optimized and
sanitizer components agree, with 30 checks and two imports each, without
processing audio. The configured nine-word core bank also matches the bank
derived from the authenticated original builder and retained seed inputs;
those nine original live words were not directly captured. Broader writer and
sample-rate ownership limits remain explicit. Retuning these controls is not
justified by the overshoot. This comparison does not prove core state/audio or
absolute input normalization. Both owned executables and the workspace are
removed after retaining observations and provenance.

### Transparent native Room input observation

Four further native captures complete once. Both plain recordings first match
their complete Room24 WAV/raw/probe anchors; both observed recordings then
match those outputs exactly. Each observer supplies exactly 262,144 records,
with fixed coverage, valid word ranges and zero queue faults. The temporary
observer adds no synthesis or gain changes. One include-path compiler failure
before binary creation is retained separately from successful compilation and
all four captures; it is corrected by an include-only amendment.

Neither preset has an incoming double sample outside Room's Q23 storage
interval, so Room's input conversion adds no amplitude-range clipping in these
captures. CXS already reaches Room with 3,044 left and 2,978 right near-rail
samples across the full native recording. Its first-region wet state is exactly
zero; dry and combined return equal the incoming signal there. The initial
native boundary shape therefore precedes Room's wet return. This identifies a
boundary, not the faulty upstream stage or an original absolute bus scale.

VerbPad's first-region native weighted-mono RMS is −24.534 dBFS, dry-left
−54.637 dBFS and stored wet-left −38.085 dBFS. Its held input decays to about
−105 dBFS while stored wet-left remains −28.987 dBFS; Room history dominates
the held return. The earlier original physical-snapshot values remain a
separate, coarse observation: they do not establish consumed order, aligned
audio or equal input domains, and no gain factor is fitted from their ratio.
Native full-window metrics include preroll; original `full_observed` does not.

All seventeen native streams and five apertures are retained in the
[scalar report](../validation/room-native-ingress-4.csv). Stored wet/previous-wet
fields are not isolated interpolated wet-return terms. All 46,137,344 bytes of
physical tap data, audio, both owned binaries and case workspaces are removed.
Earlier high-pass/EQ/distortion boundaries and remaining core arithmetic/state
questions are investigated separately; no Room default is promoted.

### Earlier native boundaries and actual Room arithmetic modes

A further four-capture observation reuses the existing bounded stage counters
on the current source. Both plain anchors and both observed full WAV/raw/probe
streams remain exact. Twenty-five stage boundaries over five regions supply
262,144-frame coverage. These counters record calls; intermediate voice and
sum values above one use different domains and are not clipping judgments.

CXS first reaches the observed EQ output endpoint at frame 65,618, with EQ
input bounded below 0.515 in the first region. Chorus subsequently produces
values up to 1.290905 there and 1.371614 across the full recording; the next
Phaser API output is bounded again. The common high-pass ingress has no
above-one calls. Neither preset crosses above one at the final pre-output
boundary, which does not clear clipping at earlier stages. All maxima,
first-crossing fields and call counts remain in the
[stage report](../validation/room-upstream-stages-4.csv).

VerbPad's insert-to-chorus interval contains an additional important stage:
Character **Cabinet**, selected by raw282=8. Raw225=6 and raw226=62 are its
Amount/Tune, not the selector. The interval also includes widening, post-insert
gain and FilterBank. Its regional maxima must not be interpreted as an
instantaneous gain measurement. The active imported Cabinet approximation is
now compared separately with the maintained recovered word-domain component.

Two fresh stock original captures also retain the previously omitted high
arithmetic-mode fields. The observer rebuild is byte-identical to the earlier
qualified binary, with its existing CLI checks/calibrations explicitly reused.
All 3,068 records per preset have S0/S1/RM/SM zero. Every possible mode was
allowed prospectively. Strict stock audio, full program, owner, trace, MMU,
fault and restored-NOP gates pass. This closes the mode assumption for these
observations and the reviewed local path to Room core; lower lazy condition
flags and universal state equivalence remain outside scope. No mode change is
justified. All owned observers/renderers, audio, traces and workspaces are
removed after retaining scalar evidence.

### Applied local Classic Chorus and Rotary noise-cell corrections

The Expanded imported Classic Chorus path incorrectly selected the native
profile, adding a delayed tap controlled by A104. The recovered Classic
producer preserves A104 as publication-only; its audio program does not consume
it. The local correction selects the existing imported-Classic profile for
that selector and provenance only. Other chorus algorithms, gain, delay,
feedback, phase, primary Mix and native/research behaviour are preserved.

The new independent regression fails against the old source and passes 720
optimized pairs after the correction, including live edits, reset, tails and
nonvacuity. Its first sanitizer run exposes another defect in the existing
Rotary random waveform: a negative floored cell converts directly to unsigned.
A separate unchanged-source public Rotary/noise test reproduces that undefined
conversion. It is not treated as grounds to discard the Classic correction.

The second narrow fix converts the floored cell through signed64 before the
defined unsigned32 modulo operation. Actual internal phase callers span
[-0.5, 2), so their integer cells span [-8, 31]. Hash, seed, phase and gain are
unchanged; arbitrary external phase values are not newly qualified. Nine
independent negative/positive wrapped-cell oracles, interpolation/hold,
reset/seed and public lifecycle controls pass under sanitizers. The combined
source then passes all 720 pairs in both optimized and ASan/UBSan builds.
The original failures and initial incomplete sanitizer coverage are retained.

Both fixes and the maintained existing test are applied to the local working
tree. The subsequent [300-preset qualification](classic104-bank-300.md) completes
all 600 baseline/candidate captures, with every historical baseline bridge and
all 47 strict nulls exact. All 160 zero-authored-Mix rows are also tested exact;
zero authored Mix alone was not assumed to prove a runtime null. Full-window
PCM24 near-rails decrease from 156,892 to 154,439, but four existing rail cases
worsen and eleven large full-window level deficits remain. All 1,200 regional
rows and level regressions are retained. These findings motivate the connected
Chorus and Cabinet investigations; they do not establish complete sound parity.
No Room candidate, Cabinet replacement, main push or installation follows from
this cohort. All owned unit and capture scratch is removed.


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
