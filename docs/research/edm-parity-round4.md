# EDM control fidelity: FM admission, Classic delay and Noise Volume

Three control-consumption defects are corrected on top of `5b74023`. The final
256-preset replay changes 117 outputs and leaves 139 byte-identical. Among changed
presets, 50 held-spectrum errors decrease and 67 increase. Every regression and
regional metric remains available. These control fixes are bounded progress
against calibrated stock OsTIrus software, not universal whole-patch improvement,
physical-hardware acceptance or complete TI2 parity. The final three-fix native and all-target SDK qualification passes; historical
two-fix qualification remains retained under its original hashes.

The earlier FM+delay-only replay changed 28 outputs and left 228 exact. All outputs
matched the expected composition of independently compiled FM and delay candidates;
22 held-spectrum errors decreased and six increased before the noise correction.

## Investigator campaign

All256 **new** preset investigators completed one assigned review each. The final
independent audit passes with zero errors:256 unique actual identities,256 terminal
reports, all4-region metrics/control/source checks and preserved prior-round
reports. Seven exact duplicate groups leave249 independent raw/reference pairs.
The read-only reviewers used the frozen bank evidence; root separately executed
the new controlled reference captures, candidate experiments and final replay.
No reviewer generated audio or edited runtime source. The complete cascade matrix
and provenance hashes are retained with the local campaign evidence.

Source-reference formatting/relocation amendments for022/190 are recorded
separately; measured data and hypotheses were unchanged. The qualified retained
consumer headers differ from022's copied prototype only in comments/formatting;
root verified code-token equivalence before removing the completed scratch copy.

## Static Classic FM

A nonzero base FM amount must not depend on an otherwise neutral modulation
assignment. The existing consumer was prepared only when another destination
requested it. The correction admits the existing internal-source consumer for
ordinary noncoupled Classic OSC2 with nonzero static amount. Advanced/wavetable,
HyperSaw, coupled, external-input and TI-disabled paths retain their guards.

Original fixed-phase controls and independent note/amount/source heldouts support
assignment neutrality for all four internal FM sources. The new source1/2/3
heldouts exactly reproduce the preexisting assigned consumer in native output;
held spectral errors decrease 56.039→39.338, 53.445→37.374 and 59.226→21.171 dB.
Factory free-phase/history cases are not universal assignment nulls: preset005
remains a measured counterexample, including at FM0. These results qualify
consumer admission, not the approximate FM transfer or every factory phase law.

## Classic delay does not consume Tape Bandwidth

Selective delay assignments used the broader processor, which unconditionally
filtered its feedback/input through the Tape-only bandwidth control. In authored
Simple/2:1 controls, changing that inactive control moved native full-output level
by 48.191/48.156 dB; the original was byte-identical. The same defect affected
HappyLd BB by 1.004 dB. Fourteen Classic bandwidth null pairs, including seven
independent mode-breadth pairs and actual HappyLd controls, pass in the original
and corrected native path. Tape provides an active original positive control.

The correction bypasses that one filter for imported selective Classic paths.
Native-authored, Expanded, research and Tape semantics are preserved. It does
not claim recovered selective delay color/depth, send, topology or feedback laws.
The separate delay-only bank changes four presets: HappyLd BB, BassLeadBB and
PVDLead QR improve in held spectrum; Thalium regresses. No new rails appear.
BassLeadBB's held spectral error falls 56.260538→6.405106 dB, with held level
error −16.087236→−6.285608 dB. Raw audio is never normalized or fitted.

## Every joint held-spectrum regression remains visible

| Slot | Preset | Baseline error dB | Joint error dB |
|---|---|---:|---:|
| 052 | GaceBs  BB | 8.029365 | 8.281250 |
| 096 | Padder  BB | 8.945942 | 9.055237 |
| 118 | ES Very Lo | 9.712023 | 10.658182 |
| 144 | T-X BassMH | 16.569376 | 16.805293 |
| 147 | Thalium | 11.238894 | 12.675398 |
| 234 | CXS Vintag | 41.153932 | 41.923626 |

Full, attack, held and release metrics remain in the scalar artifact; a held
ranking does not replace the other regions. GaceBs BB/T-X Bass regressions survive
U1 controls. Padder's discrepancy survives FX-off controls. ES Very Lo and
CXS Vintag retain connected source/FX history findings. These observations do
not invalidate the separately demonstrated admission contract or establish a
complete alternative FM model.

TrncKickQR has 994 new native rail-indicator samples versus zero native-baseline
samples. Its original frozen full-patch reference already has 9,036; fresh
canonical controls have 9,118 and remain a separate cohort. Flattening EQ removes
native clipping; isolated EQ clips in both baseline (654) and FM candidate
(2,908), and in the fresh original (224). Preserve the gate correction while
tracing source/EQ/nonlinear operating point; neither rail count nor a gain tweak
proves correct transient/headroom behavior.

## Thalium cascade exposes another real control defect

The delay correction improves Thalium with isolated delay, while its full patch
regresses. Removing EQ or chorus alone does not explain the change. The original
responds to FilterBank type and frequency routes at static Mix0; native does not.
Matrix destination96 is **FilterBank Frequency**, not Mix. Early root shorthand
calling its routes Mix routes is corrected; actual edits/audio are unchanged.

Twenty-four authored family controls establish that original families1–4 respond
to Mix, while inserted filters5–11 ignore it. Both static admission and series-Mix
semantics were missing in the native default path. An isolated third candidate
restores those contracts without changing coefficients, algorithms or gain.
All 72 prior original/baseline/delay-candidate audio hashes repeat exactly in its
24-cell replay. Direct tests cover all types, three rates, held Mix edits,
neutral assignments, bypass/reset, allocation and optional-profile exclusions.

That candidate changes nine factory outputs versus the two-fix joint baseline:
five held-spectrum improvements and four regressions, with no new rails.
Thalium worsens further (12.675→23.596 dB). It is preserved as a supported control
correction with unresolved algorithm defects, rather than discarded or promoted
as a complete fix. Its patch and regression source are retained separately.

Nineteen new Pole/Slope controls identify a concrete connected defect. For each
LP9/HP10/BP11 × Slope0/127 combination, original Poles0/64/127 produces three
distinct outputs; native produces one. The current VariSlope implementation
ignores retained raw279 Poles2–6 and instead uses raw280 Slope as a 1–6 tap index.
The actual independent Pole/Slope law needs recovery; no guessed reassignment,
output gain, limiter, preset exception or relaxed acceptance target masks it.
Read-only handler/core snapshots are bounded leads, not sample-exact stage taps
or proof that a linear listing of data tables is executable code.

## Verification and boundaries

Full native tests and allocation/state/rate checks pass for all three combined
runtime fixes. Native, ARM32 and ARM64 builds and the complete wrapper pass,
including resource-backed 256-preset audio/state checks, Engine Thread, adapter,
visual/skin and full/compact host round trips. Counts remain 605 native fields,
451 editable fields and 5,728 internal parameters; compact host has 4,009 slots.
The full host passes19/19 with zero warnings. Compact passes19/19 with its1,723
known reserved-slot warnings and no audio warnings or failures. The historical
two-fix run had three clipping warnings; its logs remain tied to that earlier
source, and this host result does not erase the final bank rails below.
No failure is waived. These unpaced correctness tests are not CPU comparisons.
The maintained final renderer reproduces all256 evaluated candidate outputs
byte-for-byte. A clean rebuild from immutable5b plus the retained two-fix patch
also reproduces the noise candidate binary and complete engine header exactly.

The primary cohort reuses the hash-verified original reference bank honestly:
48 kHz, block256, 288,000 frames, notes48/55/60, factory clock supplied as host
BPM, unchanged resources, offset0 and no fitting. New canonical reference controls
are separate. Seven exact duplicate pairs leave 249 independent bank observations.
Original cross-DSP handover/allocator caveats remain; no universal lane-limit
claim follows. Firmware, tables, reference audio and snapshots stay private.

Owned SDK/native build artifacts and copied resource fixtures were removed after
source, recipes, logs, hashes and scalar evidence were retained. Original inputs,
protected DSP Lab environment and release/rollback packages remain untouched.
The FilterBank prototype remains separate from these qualified runtime edits.
Qualification involved no package installation or device restart. Git integration
is separate from the recorded research and validation runs.

## Further Ring investigation remains isolated

A separate factorial study found that ordinary wavetable Ring uses raw source
samples and a linear amount, while Classic Ring uses calibrated audible samples
and the recovered auxiliary curve. Twenty characterization and 24 independent
note/amount controls distinguish curve-only, input-only and combined hypotheses.
The combined amount-response error is below 0.000011 dB against the same-note,
same-source raw127 anchor; primary audio remains unfitted. Original and prior
native characterization hashes repeat exactly, and all native Classic/Ring0
nulls remain exact. Amount response is not waveform, phase or complete Ring parity.

The combined candidate's factory bank changes exactly five presets: four improve
in held spectrum and FunkyhatBC regresses (12.084→20.314 dB), without new rails.
Its level error increases +8.358→+19.877 dB. Twelve Funkyhat controls show that
noise, EQ, Character, distortion, FilterBank, open-filter and table0 interventions
do not completely remove the counterexample. A simple volume boost is not justified.

Sixteen dry-source controls match original endpoint levels within 0.051 dB.
Twelve separate FM controls preserve primary OSC2 levels reasonably while exposing
a stable WT/WT Ring level deficit in the authored cohort (about −5.56 dB after the
combined correction). Those authored conditions do not explain the actual-preset
counterexample. The original Ring input/timing law remains unresolved. All three
factorial patches are preserved; they are neither discarded based on ranking nor
integrated as a complete fix. Completed copied headers/executables were removed
with source/recipe/scalar/hash evidence retained.

## Noise Volume: another exposed control defect and correction

Funkyhat's RingOff control exposed a distinct noise discrepancy. Eight explicit
neutral-color controls show that original Noise Volume follows the already
recovered auxiliary curve, rather than native linear scaling. Its response at
raw19/55/95/123/127 agrees with independently captured original Ring responses
within 0.000125 dB. The curve-only correction reuses that curve without the
Ring-specific multiplier; RNG, Noise Color, smoothing, topology and normalization
remain unchanged. Twenty new amount/note/color controls pass the declared
0.15 dB response target with maximum error below 0.000165 dB. Fourteen matrix
controls also support applying the offset before the curve within that response
target; precise fractional modulation units remain bounded by those measurements.
The white-noise endpoint still differs by +2.962 dB, and Color127 by −0.115 dB.
No fitted noise gain or RNG replacement hides those differences.

The noise-only prototype changes 102 bank outputs: 35 held-spectrum errors improve
and 67 worsen, including tiny fixed-point endpoint changes. All regional metrics
and increased rail indicators at slots001/057/075/121/241 remain recorded.
Funkyhat improves to 6.581 dB held-spectrum error and −0.324 dB level error without
any Ring change. Eighteen fresh controls for Cherie KS, UltimateKS and FutrHeliBB show that all six
NoiseOff native pairs remain byte-identical. FXOff and OSC3Off do not remove the
regressions, while substantial source/filter/envelope discrepancies remain even
with noise and FX disabled. Twelve separate Noise Color controls show a stable
Color79 endpoint error of +2.845 dB: the corrected noise is still louder than the
reference, rather than simply too quiet. This supports preserving the static
curve correction while continuing connected source/filter/envelope and Noise
Color work. It does not establish a specific missing-harmonic or RNG diagnosis.
The final three-fix native/ARM SDK qualification above passes. The known
whole-patch spectral regressions and rails remain unresolved acceptance limits.

The first noise characterization accidentally inherited Color0 from the probe
rather than the stated Color64; it remains recorded as actual Color0 and supplies
no neutral-color claim. A separate explicit Color64 profile and independent
Color64/127 heldouts supply that evidence. Matrix launcher parse and controller-
unit failures occurred before valid audio and remain recorded separately.

## Final three-fix rail indicators remain unresolved

These are raw rail-indicator sample counts in the unchanged full-patch cohort,
not proof of a faulty stage. The original bank and native renderer have distinct
headroom, source and nonlinear behavior. No limiter, level compensation or preset
exception was added to make these counts pass.

| Slot | Preset | Native before | Native three-fix | Frozen original |
|---|---|---:|---:|---:|
|001|Cut KS|30|32|0|
|057|PressureKS|279|284|12407|
|075|Beatbox KS|1053|1061|0|
|121|PressureKS|279|284|12407|
|213|CHUNK O'|962|1219|0|
|241|CXS BASS11|50|51|16|
|249|HAT1|16|20|0|
|252|TrncKickQR|0|994|9036|

PressureKS057/121 is one of the exact duplicate pairs. The TrncKick source/EQ
cascade above remains separate from the original reference's existing clipping.
These unresolved rails remain part of qualification and future stage tracing.


The final independent review confirms the recorded source, native/ARM/SDK and
replay evidence while retaining all67 held-spectrum regressions and increased
rail indicators. Qualified build folders, copied resource fixtures, generated
media and owned experiment executables/headers were removed after hashes and
recipes were saved; original inputs, reference assets and releases remain.
The one interrupted launcher left two nested DSP Lab workspaces; the final check
identified them by timing and exact recorded-log prefix and removed both.
