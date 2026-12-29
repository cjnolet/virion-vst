# Native TI2 filter modes and validation

Virion now implements every TI2 main filter mode in native audible DSP. Filter 1
supports Low Pass, High Pass, Band Pass, Band Stop, Analog 1 Pole, Analog 2 Pole,
Analog 3 Pole and Analog 4 Pole. Filter 2 supports its four classic modes. Analog
pole selections are distinct output taps of the recovered nonlinear ladder, not
substitutions with classic low-pass filters. Complete EDM sound parity remains
unfinished.

## Recovered native components

The image is the user's Downloads `Access-Virus-Ti.zip`, member
`Access Virus TI.bin`, SHA-256
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
Inspection and the calibrated audio reference explicitly select TI2.

The classic coefficient generator at P:$A05 interpolates a 9-by-32 feedback
surface, a frequency curve and shape-dependent resonance compensation. Shape
routines are $A58/$A6B/$A7F and $50238. The native port retains accumulator
fractions until the same signed-word transfers as the firmware.

Serial 6 dispatches to $AC5 and its two-section loop at $AD9. Its coefficient
ring begins consumption at $B35 and wraps from $B39 to $B30: treating the next
five coefficients as $B3A–$B3E would read unrelated data. The recovered cascade
uses the verified ring order, scaling mode and rounded five-product sums. Other
classic filters use a single section followed by an exact identity section.

Analog processing uses the two substeps at $50088–$500BF. It includes nonlinear
`2*x - x*abs(x)` shaping, four ladder stages and feedback. The self-modifying
selector at $5013A chooses output stores at $500B0/$500B4/$500B8/$500BD, which
identify the one-, two-, three- and four-pole taps. All four are ported into
original native integer code. The cutoff/resonance/oscillator-drive conversion
at $50001–$50072 is also ported, including exponential interpolation, limiting,
shaper drive and stage coupling. A separate two-word dither recurrence at
$50073 seeds resonant behavior from silence; native scheduling updates it at
control boundaries with a deterministic initial phase. Analog 1 also applies the
recovered post gain at $5018C outside the feedback loop; the other taps keep
their own output scaling. This post gain is included in the coefficient checks.

| Differential check against actual firmware instruction execution | Passed |
| --- | ---: |
| Classic coefficient cases | 32,768 cases / 163,840 words |
| Analog cutoff/resonance/drive cases | 32,768 cases / 229,376 words |
| Analog dither and both persistent words | 32,768 cases |
| Live classic/cascade output and history checks | 47,328 samples |
| Live analog output and all five state words | 15,264 samples |

Live checks cover all four analog taps, extreme drive/resonance, classic shape
selection, cutoff endpoints and both 44.1 and 48 kHz. The analog trace waits for
the actual final state store across intervening interrupts. The single-section
trace records SR before its unconditional scaling-mode bit set; the verifier
accounts for that instruction. Signed rounding ties and saturation retain their
previous standalone differential coverage. All 14 native test executables also
pass AddressSanitizer and UndefinedBehaviorSanitizer after the Analog 1 gain
correction.

These checks establish the stated arithmetic and control assignment, not full
hardware parity. Live inspection uses a separate full interpreter build that
logs out-of-range reads during initialization. Its complete-device audio parity
is unproved. Audio comparisons use the unchanged, pitch-calibrated Ostirus JIT
reference. No interpreter or firmware backend runs in native rendering.

## Native integration and resource requirements

`ti2_filter.hpp` and `ti2_analog.hpp` implement fixed-storage coefficient and
sample processing. Every lane owns its history. Control updates preserve state,
and the native audio path allocates nothing. Resource loading/copying occurs
outside rendering. Both 44.1 and 48 kHz are supported; other rates are rejected
when these resources are installed.

The native float/Q23 adapter reserves three guard bits and restores the same
linear gain on output. This is a native adapter choice: TI2 ingress/egress gain,
voice scheduling and initial phase remain unproved. At the version 2 checkpoint, the Hz/Q bridge, key tracking, linked cutoffs,
modulation depths, filter-envelope timing, Split routing and Serial crossfeed
were approximate. Later resource versions extend this coverage as described
below.

All 43 analog presets in the banks use the recovered analog kernel. The classic
resource path is active for 135 presets, including 26 analog presets whose second
filter uses it. The earlier classic-only checkpoint covered 109 presets and is
preserved in [ti2-filter-integration.json](ti2-filter-integration.json).

The new private version 2 resource is required for analog modes. Selecting an
analog mode without its data fails before rendering; it never substitutes a
classic filter. Imported analog mode and oscillator-drive identities survive
native preset conversion/serialization. Re-import original MIDI/SysEx when
working with older converted presets that lost analog-mode identity.

## Final full-bank comparison

All 256 presets were rendered with an immutable native binary, the same
six-second 48 kHz chord/release fixture and previously hashed TI2 reference audio.
The baseline is the earlier amplitude-recovered engine with approximate filters.
Main metrics use zero offset and no gain, pitch, phase or normalization fitting.
All outputs are nonsilent. The 109 previously measured classic presets remain
byte-identical to their classic-only checkpoint.

| Metric, all 256 presets | Baseline | All main filter modes |
| --- | ---: | ---: |
| Median spectral magnitude RMSE | 28.05 dB | 25.24 dB |
| Median absolute envelope RMSE | 0.06995 | 0.07092 |
| Native presets with clipping | 15 | 11 |
| Total native clipped samples | 467,239 | 290,664 |

Spectral error improves on 116 presets. Among 214 presets without clipping in
any of the three renders, median spectral error improves from 28.96 to 26.03 dB.
Some modes/presets worsen; waveform SNR remains poor. The fixture also clips 26
reference presets, so clipped cases cannot validate an unclipped sound match.

**The EDM patches do not yet match Ostirus completely.** Major remaining gaps
include gain/routing, complete envelopes/modulation, oscillator transformations,
saturation and effects. Preset statuses remain `pending_validation`. No CPU
advantage at matching sound is established. Complete per-preset, per-mode and
unclipped-subset results and hashes are in
[ti2-all-filter-modes.json](ti2-all-filter-modes.json).

## Reproduce

Generate resources from the user's local loader stream:

```sh
python3 research/extract_filter_tables.py \
  private/firmware-analysis/private/vti_2/command.words private/ti2-filter-v2.tables \
  --verification-image private/ti2-filter-program.words
```

The resource header is `VirionFilterTables 2`, followed by labeled classic
feedback (288), frequency (32), gain0–gain3 (9 each), analogResonance (17),
analogWarp (18) and exponential (65) signed-word sections. Version 1 resources
remain readable for classic filters. Malformed loads fail atomically. Tables,
verification images, firmware, memory dumps, audio and sampled wave libraries
stay private; none is distributed with these changes.

Build `ti2-filter-controls-check` and `ti2-analog-controls-check` in the optional
reference CMake project, then run them with the resource and verification image.
For live captures, use the separate `DSP56K_FORCE_INTERPRETER` build and temporary
inspection accessor documented in the amplitude report. The memory tracer accepts
`filter-controls`, `filter-samples`, `filter-single-samples` and `analog-samples`.
Three standalone native trace verifiers are under `research/verify_*filter_trace.cpp`
and `research/verify_analog_trace.cpp`. Restore the accessor after research.

Use `render-sequence ... --ti2-filters private/ti2-filter-v2.tables`, optionally
with `--ti2-envelopes private/ti2-envelope-v2.tables`. The bank comparison script
accepts `--filter-library` and `--envelope-library` and records both hashes.
In a host, call `Engine::setTI2FilterTables` outside rendering before selecting an
analog patch. It copies its data and refuses replacement during active notes.

### Voice Shaper and Digital saturation

Generate the version 5 resource from the same local loader stream to enable
voice Shaper on the recovered ordinary TI2 serial and parallel routes.

```sh
python3 research/extract_filter_tables.py \
  private/firmware-analysis/private/vti_2/command.words private/ti2-filter-v5.tables \
  --version 5
```

Pass the version 5 file to `render-sequence` or `scripts/build_mpc.py` using
`--ti2-filters`. The Shaper uses a signed wrapping transfer after Filter 1
with the recovered drive-dependent gain. Filter 2 keeps its own input and
coefficients. Version 4 resources are still supported and use the earlier
playback path.

Version 6 adds Digital voice saturation for imported ordinary Serial 4 and
Serial 6 patches with classic filters. Generate it from the same local loader
stream and supply it as the filter resource using the existing flag:

```sh
python3 research/extract_filter_tables.py \
  private/firmware-analysis/private/vti_2/command.words private/ti2-filter-v6.tables \
  --version 6
```

Older resources remain readable. A version 5 resource retains the earlier
Digital playback path. The recorded full-preset comparisons still have level
and spectral differences beyond the recovered transfer.

Version 7 adds the Soft transfer and its drive-dependent output gain for
imported Serial 4 patches with classic filters. Supply version 7 to the
existing `--ti2-filters` option. Older versions retain the previous Soft
playback path.

```sh
python3 research/extract_filter_tables.py \
  private/firmware-analysis/private/vti_2/command.words private/ti2-filter-v7.tables \
  --version 7
```

### Complete voice saturation selector

Version 8 extends the private filter resource to all 15 Saturation Curve
choices. Generate it from the local TI2 loader stream.

```sh
python3 research/extract_filter_tables.py \
  private/firmware-analysis/private/vti_2/command.words private/ti2-filter-v8.tables \
  --version 8
```

Pass `--ti2-filters private/ti2-filter-v8.tables` to `render-sequence` or
`scripts/build_mpc.py`. Resources 1–7 retain their published selector coverage.
The loader also recognizes the earlier private full-selector version 7 by
its section names. The MPC control and SysEx field 49 retain their existing
IDs and enumeration. The post-voice Distortion effect is separate.

| Selector | Recovered signal processing |
| --- | --- |
| Off | Bypass the saturation stage |
| Light, Soft, Middle, Hard | Signed interpolated transfer, with individual curves and gains |
| Digital | Fixed-point scaling and clipping |
| Wave Shaper | Interpolated transfer with a wrapping signed coordinate |
| Rectifier | Drive-dependent asymmetric fold followed by a high-pass stage |
| Bit Reducer | Signed quantization with nearest-even rounding and truncated reconstruction gain |
| Rate Reducer, Rate+Follow | Phase-accumulator sample and hold. A captured value is heard on the following sample |
| Low Pass, Low+Follow | First-order low-pass with interpolated coefficients |
| High Pass, High+Follow | First-order high-pass with interpolated coefficients |

The classic voice stage runs after Filter 1 in Serial 4, Serial 6, Parallel
and Split. Parallel Filter 2 receives the same unsaturated source mix as
Filter 1. Split Filter 2 receives its own oscillator bus. The analog ladder
uses its own transfer, with Oscillator Volume supplying drive for TI imports.
The Follow variants use the note and patch transpose.
Original control reads showed that pitch bend and portamento do not drive
these variants. Each Virion Unison lane carries its own saturation history.
Selector changes reset that history. Stable independent Filter 2 branches
keep their history.

With pinned interpreter execution of the original routines, the new modes
matched 704,512 signed output words and 27,136 final state words across the
component fixtures. This includes all 128 drive settings for Light, Soft,
Middle and Rectifier. The three softer curves also matched Hard's measured
pre-drive placement in Serial 4 and Parallel. At 48 kHz, separate calibrated
reference renders confirmed an audible Filter 1 effect for every active
selector in Parallel and Split. Parallel Filter 2 endpoint renders were
byte-identical to Off. The largest Split and Serial 6 endpoint residual was
about −132.45 dBFS peak. Native integration tests exercise all 14 active
modes in the four routings at 44.1 and 48 kHz, including render partitioning,
resource rejection and allocation checks.

The isolated saturation study on the `5a21d51` DSP base used all 256
unedited EDM factory programs, their authored tempos and calibrated OsTIrus
software captures at 48 kHz. The score is whole-render spectral-magnitude
RMSE in dB, at zero offset with no fitted gain. From the version 6 baseline
to the full selector the median fell from 12.40 to 11.06 dB. Forty-eight programs improved, 25 regressed and 183 produced
identical Virion PCM. Near-full-scale sample counts fell from 28,594 to
15,443. Every preset that reached that threshold with the full selector already
reached it in the baseline.

Two regressions led to additional Filter 2 corrections. In Heave HS, the
recovered Serial 4 path exposed excess fixed LFO2 cutoff depth. Applying the
measured 32-step depth reduced its near-full-scale samples from 12,097 in
version 6 and 107,640 in the initial full-selector integration to 332 in the
final replay. A Serial 6 change that fed all Filter 1 cutoff modulation
into linked Filter 2 brought Offline KS from 17.59 to 10.57 dB, compared
with 35.59 dB in the earlier integration. Later firmware isolation showed
that the direct Filter 1 cutoff destination is shared and the dedicated
Filter 1 LFO depth is local. The full bank still has whole-patch
differences. In isolation,
SpaceLift improves with its LFO2 cutoff depth neutralized, and ES Highpas
improves with the wet processing bypassed in both engines. These controls
leave other voice and effect differences beyond the saturation transfer
itself.

The integration replay against `3f9bcd2` confirmed byte-identical output
for all 256 programs with the published version 7 tables. With version 8
tables the median spectral error fell from 12.02 to 10.96 dB. Forty-six
programs improved, 19 regressed and 191 remained byte-identical.
Near-full-scale sample counts fell from 27,153 to 15,452. All presets
that reached near-full-scale in the integration replay also did so in
the baseline.

### Filter routing and common controls

With the full filter resource, a TI import uses the current Routing control
to select its filter topology. Serial 4 uses two two-pole sections. Serial 6
uses the four-pole Filter 1 followed by the two-pole Filter 2. Parallel feeds
both filters from the same mix. Split sends oscillator 1 and its sub to
Filter 1 and the other source bus to Filter 2. The ladder follows the same
routing choices. Its transfer bypasses the separate Saturation Curve stage.
In a TI import, Oscillator Volume and Analog Drive address the same A36
value. Native-authored presets can still retain an independent ladder drive.

Serial Balance uses the signed crossfeed around Filter 1. The recovered
serial resonance interaction uses different windows for Serial 4, Serial 6
and analog. In classic serial routes, Filter 2 Band Pass shares its damped
resonance with the gain lookup. With an analog Filter 1, the Filter 2
feedforward lookup uses its neutral resonance entry while feedback uses
the effective resonance. Filter 2's branch weight is applied in the native
mixer. The firmware places that weight in the Filter 2 coefficients, so
signal levels and rounding can still differ.

Cutoff Link uses the direct modulation of A40 and A41 before applying the
signed A41 offset curve. A TI import preserves the absolute and linked
interpretations of the same A41 step. The MPC's two controls stay in sync
when Link is toggled or the patch is recalled. Filter-specific envelopes,
key tracking and dedicated LFO depths act afterward, in their own filter. Key tracking uses
the played note, patch transpose, matrix Transpose and pitch bend. With
portamento, the filter tracks the destination note immediately. The
coefficient generator applies the sample-rate correction to the signed
cutoff coordinate before clipping. The MPC response view uses the same
static cutoff, model and filter-drive rules as the engine.

The verification includes exact control-word comparisons for the original
serial resonance routines, separate Analog Parallel and Split source
tests, and 175 controlled Cutoff Link and key-tracking conditions in the
calibrated software reference. Native tests cover both 44.1 and 48 kHz,
live Routing and Saturation edits, Cutoff Link modulation, the A36 alias
and allocation-free rendering.

Oscillator 2 HyperSaw interprets the stored Filter Env → FM/Sync and
Velocity → FM/Sync controls as Cross-Sync depth. The native path adds
their signed fixed-point contributions before applying the Cross-Sync
range. Held notes follow depth edits at the next HyperSaw block. The
original firmware also has two assignable matrix receivers for Cross-Sync.
Their complete scaling and update order remain open.

In the Offline KS trace, disabling the dedicated LFO2 → Filter 1 depth
left the linked Filter 2 coordinates identical across 2,092 active
updates. Disabling the assignable LFO2 → Cutoff destination instead left
Filter 2 at its minimum coordinate. The original one-shot saw starts
with two raw cutoff steps per signed depth step in this measured
assignable LFO2 → Filter 1 mode. Virion now uses that depth. The saw
envelope clock and contour still use the native approximation, which
leaves a measurable difference in this preset.

#### 256-preset signal-chain replay

The final filter signal-chain change was compared with published Virion
revision `9988939` using the same version 8 resource and the same calibrated
OsTIrus reference captures. Each render used the unchanged six-second,
48 kHz chord/release fixture and the preset's authored tempo. Spectral
magnitude RMSE uses zero offset and no fitted gain.

| Metric | Published baseline | Filter signal-chain change |
| --- | ---: | ---: |
| Median spectral magnitude RMSE | 10.96 dB | 9.62 dB |
| Near-full-scale samples | 15,452 | 16,591 |
| Presets reaching near-full-scale | 33 | 32 |

107 presets improved, 63 regressed, and 85 rendered byte-identical PCM.
One changed render had a negligible score difference. Every preset that
reached the near-full-scale threshold had already reached it in the
baseline. Parallel, Serial 4, and Serial 6 improved at the route median.
Split moved from 16.46 to 16.57 dB.

The recovered keytracking law accounts for the additional near-full-scale
samples in CHUNK O' and for spectral regressions in Terminated and Beam KS.
The linked cutoff path accounts for most of the increase in Beatbox KS.
Those preset results leave open interactions with the rest of the voice
and its gain staging. Offline KS measured 17.95 dB after the verified
depth correction, versus 26.47 dB with the corrected routing alone and
10.57 dB in the published baseline. The documented analog branch scaling,
HyperSaw matrix receivers and other whole-voice differences remain open.
The replay qualifies the stated control behavior and quantifies its audible
effect in software. Hardware performance and full TI2 sound parity remain
unverified.
