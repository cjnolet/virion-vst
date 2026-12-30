# Rectifier ordering and remaining quiet sources

This continues the [R9 corrections](level-cascade-fixes-r9.md) with a third
supported runtime fix. Imported Rectifier with active EQ at 48 kHz now runs
**Rectifier → EQ → common output high-pass**. The previous path was high-pass
→ EQ → Rectifier. Flat EQ, native-authored processing, other sample rates and
the separately deferred carrier-bank path retain their existing behavior.
The Rectifier transfer, wet/dry law and delay are not retuned.

No normalization, limiter, preset exception, authored-feature suppression or
relaxed acceptance threshold is used. The
[complete scalar record](../validation/level-cascade-fixes-r10.json) retains
every preset and newly exposed level regression. Remaining clipped and quiet
patches are not all resolved.

## Original evidence

Eight original conditions cross selectors Off/Rectifier, Drive 0/66 and Mid EQ
64/114. Other source/filter/FX controls are neutral, with singleton Unison,
fixed Phase 1, Patch Volume 100, note 57 and 48 kHz/block 256. Four existing
observer sites give 32 captures. Each passes sealed-golden/plain/observed PCM
equality, complete 512-control readbacks, two DSP mappings, zero faults,
restored NOPs and zero dropped records. Flat EQ correctly skips the two EQ
sites; their empty traces are required negative controls.

Selecting Rectifier changes the signal already at EQ ingress, including Drive
zero. Restoring the captured EQ output gain and applying the known high-pass
recurrence reproduces all 2,016 checked output transitions exactly. The first
transition per vector remains excluded because its prior history was not
observed. Off ignores Drive 0/66 exactly. A separate root replay independently
checks every witness and validity receipt. Thus the ordering is supported
without inferring it from another distortion selector or fitting a gain.

The correction is gated to active EQ. Its independent native regression checks
49,152 stereo frames across Drive 0/66/127, partial/full wet mix, flat/active EQ,
moving EQ controls and retained filter histories. The established flat-EQ
waveforms remain exact. Carrier-bank ordering is outside this new guard.

## Complete 300-preset replay

The same 256 EDM and 44 eligible user occurrences are replayed with all R9
changes, the existing eight-resource V3-room cohort, stock source/Unison/ARP,
stored tempo and the unchanged 48 kHz/block 256 chord exercise. The source
overlay preserves current main's newer Classic delay and Bit Reducer fixes.
All 300 canonical fixture identities and output/cleanup checks pass.

| Checkpoint | Near-rail sample values |
| --- | ---: |
| Prepared current-main R4–R8 baseline |64,714|
| R9 ordinary EQ/high-pass and mono-clock corrections |57,792|
| R10 including Rectifier ordering |48,017|

This is a cumulative **25.8% reduction**. No occurrence increases its clipped
count relative to R9. Nineteen output hashes change in R10.

| Preset | R9 | R10 |
| --- | ---: | ---: |
| PressureKS, each of two occurrences |13,508|11,881|
| CXS SQ2 |3,962|1,258|
| CHUNK O' |1,698|172|
| TrncKickQR |2,714|426|
| JB TriLead |3|0|

BodyROX retains R9's reduction from 363 to 21. These are near-rail counts under
the declared short recipe, not proof of complete waveform/level equivalence or
of absence of internal clipping. Original full-bank comparisons remain the
validated retained scalar baseline; this is not a fresh full-bank original
waveform comparison.

## Additional level regressions were investigated

CYCLE, Beuford and CHUNK O' acquire more than 0.3 dB additional absolute level
error. The supported ordering correction is retained while fresh matched
original/native controls independently disable Rectifier, flatten EQ, or do
both. All controls, raw metrics and validity gates are retained separately:

| Preset | Stock gap | Rectifier off | Flat EQ | Both off |
| --- | ---: | ---: | ---: | ---: |
| CYCLE |+4.605 dB|+3.137 dB|+7.074 dB|+7.143 dB|
| Beuford |−4.852 dB|−4.732 dB|−4.729 dB|−4.574 dB|
| CHUNK O' |−1.212 dB|−0.184 dB|−2.332 dB|−0.162 dB|

Gaps are native minus original full-buffer RMS, without fitted gain or phase.
The fresh canonical-control cohort is separate from the retained-bank replay;
its slight stock differences are not silently substituted into that baseline.

CYCLE's substantial excess remains with both Rectifier and EQ disabled.
Beuford retains a substantial upstream/other-chain deficit. CHUNK O's near
level agreement with Rectifier off, including the flat-EQ control, identifies
a remaining Rectifier transfer/mix/domain dependency. These controls locate
connected errors; they do not establish their full cause or justify gain
compensation. R10 improves Lift UXS's deficit from 10.726 to 9.633 dB, but that
preset remains quiet.

## BloopChat: source discrimination, no room workaround

Separate original/native dry, flat-EQ captures use the R9 closure, the same
eight resources and explicit Phase 0/1. All original calibration, golden,
512-control, repeat and fault gates pass. DSP Lab measures raw absolute band
powers with Hann windows, FFT 2048/hop 1024, on declared first and held windows,
including stereo, mono and side signals. No audio is normalized.

Similar broadband RMS conceals a different spectrum. Held mono native minus
original in the 200–2000 Hz band is −7.25 dB at Phase 0 and −4.33 dB at Phase 1.
Native 8–12 kHz power is about −52 dBFS while the original is near a much lower
−115 dBFS floor. That large relative high-frequency difference alone does not
explain a 10 dB room deficit.

A further Phase-1 four-arm control crosses voice saturation 9/Off and authored/
open Filter 2. Disabling saturation does not remove the discrepancy. Opening
Filter 2 changes native held 200–2000 Hz power by about +3 dB, while the original
changes by about zero in the saturation-9 arm. The intervention jointly changes
cutoff, resonance, envelope/keytracking and link controls; authored LFO2 cutoff
depths remain. It is not proof of a single static coefficient bug or a physical
filter bypass. Global Rate Reducer 18 is disabled in these dry controls.

Retained admission evidence confirms the recovered room is active. A suspected
route-111 admission problem is a null: its mod-wheel source is zero. Replaying
only original dry input through the room had not tested native ingress. The
new source measurements retain the upstream filter/modulation dependency;
no room gain, source amplification or saturation bypass is admitted.

## Optional Phaser remains separate

The seven affected occurrences are rechecked with the declared ninth Phaser
resource after the Rectifier correction. ES Perc Ar retains its roughly
20.115 → 6.493 dB deficit improvement; 3RD RUMBLE retains 11,139 → 6,681
near-rail values. But PressureKS rises from 11,881 to 16,499 per occurrence and
CXS SQ2 rises from 1,258 to 5,504. The corrected ordering therefore does not
finish that cascade. The resource is not promoted or silently added to Content.

## Validation and retention

Seven final focused native runs pass: effects (including 173 variants), static
EQ, EQ controls, ordinary EQ ordering and Rectifier ordering; effects and the
new 49,152-frame test also pass ASan/UBSan. Four further publication-tree checks
pass against the preserved newer-main source closure. No parameter/state field,
resource format, shared dependency pin or reported latency changes.

Two initial independent test references used the wrong partial-mix formula and
then a nonidentical full-wet arithmetic expression. Both failures are retained;
the production candidate did not change to satisfy them. Corrected references
use the established TI blend and direct wet endpoint, then pass exact checks.
The original flat-EQ trace-skip setup mistake and all sandbox/launcher failures
are retained as failures, without admitted audio results.

DSP Lab removes rendered audio, binaries, objects and header exports after
every run. Exact-owned interrupted compiler scratch is individually verified
and removed. The redundant 1.5 MB Rectifier trace payload is consolidated into
original-hash metadata and compact word witnesses; the scalar replay still
passes. Source, controls, raw scalars, hashes and failed hypotheses remain.
Original private assets, user presets, releases and rollback packages are
preserved.

No commit, push, installation, restart, hardware/listening qualification or CPU
measurement occurs here. Remaining quiet/filter/modulation and headroom errors
are explicitly open; the three supported corrections are not presented as a
complete TI2 parity fix.
