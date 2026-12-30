# EQ headroom and mono-LFO continuation

This continuation implements two supported corrections and keeps the unresolved
clipping and quiet-preset cases open. It does not normalize presets, add a
limiter, disable authored modulation, introduce preset exceptions or relax
comparison gates. The [scalar record](../validation/level-cascade-fixes-r9.json)
retains the complete 300-occurrence replay, exposed regressions and controls.

## Corrections and original evidence

Ordinary imported EQ with no active distortion now runs **before the output
high-pass**, rather than after it. The separately qualified distortion and
carrier-bank cases keep their existing paths. Native-authored and expanded
topologies are unchanged.

A narrow TI-specific overlay reuses the existing original observer lifecycle,
upstream debugger interface and DSP Lab transport. The fixed single-note probe
uses neutral source/filter/FX controls except Mid EQ gain 114/frequency 39/Q0,
Patch Volume64/100/123 at 48 kHz, and a supplemental volume 100 run at 44.1 kHz.
Plain and observed output match the sealed original renderer exactly, with
complete512-control readbacks, two DSP mappings, zero faults, restored NOPs and
zero dropped records. No private resource or reference audio is published.

The recovered Mid coefficients and internal gain-restoration word match the
actual observations. Replaying captured Mid input/history produces all 1,536
output sample words exactly. Replaying EQ restoration into the known output
high-pass recurrence matches all 2,016 observed transitions across both rates.
The first transition per vector is excluded because its prior state was not
observed; no hidden state or coefficient is fitted. EQ input is independent of
Patch Volume in this probe. These are bounded stage observations, not proof of
complete EQ or volume-domain equivalence. In particular, the unchanged input
buffer after VCA is not evidence that VCA is inactive: it writes elsewhere.

Classic **LFO1/2 Mono, non-envelope clocks now ignore retained Key Follow**.
Previously, a nonzero Key Follow prevented shared-clock selection and entered
the generic per-note rate fallback. Separate original tests qualify both LFOs:
Mono off/on, Key Follow0/52, transpose0/−12, note 48, rate100, sine pan modulation
and trigger1. The original Mono clock remains about 6.21036 Hz; the old native
clock falls to about 4.67587 Hz. Corrected native measures6.210385 Hz. All16
original repeats are exact, and all 12 unaffected native controls are exact.
Polyphonic Key Follow, envelope mode, rate modulation and LFO3 keep their
existing consumers. There is no phase offset or gain adjustment.

## Complete short preset replay

Both an EQ-only candidate and the combined candidate freshly replay all 256 EDM
and 44 eligible user occurrences. The publication-source overlay preserves
current main's newer Classic delay and Bit Reducer changes. The recipe retains
48 kHz/block256,262,144 frames, chord48/55/60 at velocity100, on 65536/off 196608,
stock source/Unison/ARP and stored tempo, and the same eight-resource V3-room
cohort. Original comparisons use the retained validated scalar baseline; this
is not a new full-bank original waveform comparison.

All300 rows complete, with matching canonical fixture hashes, no missing or
nonfinite output and verified workspace cleanup. Near-rail sample values fall
from 64,714 to 57,792, a 10.7% reduction. No occurrence increases its clipped count.
Seventy-nine output hashes change. The mono-clock change independently affects
Anabo|icJS and CLASSICARP without changing their clipped counts.

| Preset | Before near-rail values | After |
| --- | ---: | ---: |
| Opener3 BB |3,860|357|
| Modern KS |948|15|
| LA BASS4FZ |1,088|338|
| UltimateKS |867|167|
| BodyROX |363|21|
| ChampionKS |232|0|

These counts are evidence of reduced output clipping under this recipe, not
proof that every internal saturation, waveform or loudness is correct.

## Level regressions were investigated

Tech UXS, SPOON UXS, Opener3 BB and ChampionKS become quieter by more than0.3 dB
in the short replay. Fresh matched original/native controls preserve all
regressions and independently disable Delay, flatten EQ, or do both:

| Preset | Stock level gap, native minus original | Delay off | Delay off and flat EQ |
| --- | ---: | ---: | ---: |
| Tech UXS |−0.920 dB|−0.920 dB|+0.295 dB|
| SPOON UXS |−4.781 dB|−4.781 dB|−1.394 dB|
| Opener3 BB |−3.882 dB|−0.120 dB|−0.602 dB|
| ChampionKS |−6.613 dB|−6.170 dB|−1.779 dB|

Opener3's remaining stock deficit depends strongly on its authored Delay13
path. The other controls retain source/EQ/headroom dependencies. Flattening EQ
is an experimental intervention, never a shipping workaround. A correctly
placed signed-word boundary can expose an existing excessive upstream signal;
reducing its output is not evidence that the source or coefficient model is
fully correct.

## CLASSICARP: short quietness versus a full slow cycle

The mono-clock correction is a real bug fix but barely changes CLASSICARP's
short-window level. A separate40-second held capture preserves the actual
stock preset and compares only its assigned LFO1 route enabled/disabled.
All eight consecutive5-second windows are retained. No phase or gain is fitted.

The corrected stock held level is−18.270 dBFS versus original−17.115 dBFS, a
−1.155 dB aggregate gap. Individual window gaps range from−21.907 to+2.345 dB;
the quiet window recurs around20 seconds. Thus the roughly20 dB short deficit is
not a constant missing output gain. Other modulation remains relevant: disabling
the assigned LFO1 route still leaves appreciable time-dependent differences.

This longer capture also exposes4,929 native near-rail values versus zero
original. An explicit pre-fix native capture with identical controls/events
has8,609; the current changes reduce that count by 3,680. These4,929 values are
remaining failures, not newly introduced ones. The long held level changes
from−17.301 to−18.270 dBFS, which moves farther from the original's mean even
while clipping falls. The route-off arm has zero rails before and after. Full
free-running phase ownership, modulation/receiver depth and numerical domains
remain unresolved; neither these windows nor the mono-clock tests establish
complete CLASSICARP parity.

## Connected candidates remain isolated

The optional ninth Phaser resource is tested again with both corrections on
seven affected occurrences. ES Perc Ar improves from−20.115 to−6.493 dB relative
level error, and 3RD RUMBLE falls from 11,139 to 6,681 near-rail values. But each
PressureKS occurrence rises13,508→17,246 and CXS SQ2 rises3,962→5,914. The
resource is not promoted or silently added to Content. Its benefit and exposed
headroom failures remain available together for further causal work.

Three qualified positive-Drive Fold pilots test an ES input bridge, gain-bit
quantization alone, and direct integer A1 wrapping. None passes the unchanged
waveform gates. Retained active lists prove Fold15/17 use P5BE0C, without the
ES bridge; the initial static recommendation was wrong. No Fold runtime is
activated. A separate VCA derivation establishes the local rounded coefficient
and factor8; an extra downstream factor2 is not proven, so no replacement bus
scale is invented.

## Validation and delivery limits

Eleven final focused native runs pass, including173 effect variants, static EQ,
EQ controls, the16,384-frame EQ-order test, both classic mono clocks, Unison LFO
phase, held patch updates and assignable LFO endpoints. Effects/order/mono tests
also pass ASan/UBSan as recorded. Four further checks pass in the prepared
publication tree, including effects, both new regressions and Unison LFO phase;
its newer main changes are preserved. A missing test-counter macro initially stops
the new mono test at compilation; the failure is retained, then the corrected
remaining checks pass. Earlier sandbox mapping, timeout and source-closure
setup failures produced no admitted preset measurements and remain recorded.

DSP Lab workspaces remove generated WAVs, executables, objects and header
exports after each run, including failures. An investigator's two interrupted
compiler scratch folders were individually verified and removed. Only private
small source/trace witnesses needed for reproducible word replay, scalar data
and provenance remain. Original fixtures/resources, research trees, releases
and rollback packages are preserved.

No parameter/schema/resource-format change, pin upgrade, installation, restart,
commit or push is part of this continuation. R9 ARM/SDK/device/listening and CPU
qualification are not claimed. Remaining clipped and quiet patches are **not
all fixed**; these two corrections are concrete progress with all discovered
failures retained.
