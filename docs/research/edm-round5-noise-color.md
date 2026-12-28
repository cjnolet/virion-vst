# EDM round 5: Noise Color integration

The recovered Noise Color word processor matches all **20,320** original
instruction outputs in the declared full-scale/history stress cohort. This
includes signed data-word saturation. Complete-preset sonic parity remains
unresolved; the engine candidate is a private research overlay.

The frozen baseline is `1a1874caf9558e8bc5010ea0e723f067ea565e2b`.
The reference is calibrated OsTIrus software with the retained original resource
cohort. These measurements do not establish physical TI2 behavior.

## Diagnosed arithmetic error

The initial high-pass formula subtracted two already-truncated coefficients.
The original preamble subtracts before the data-word transfer. Recovering its
effective feedback word removes the observed two-LSB discrepancy without
changing any stress inputs, original outputs or tolerances. Low-pass and
high-pass both match exactly in the resulting component test.

The native adapter composes DSP Lab's sequential `biquadValue` with Virion's
existing TI word-transfer policy. It contains no coefficient tables. The caller
owns histories, the low-pass block-start seed and processing cadence. Exact
component arithmetic does not prove that those engine-level contracts match.

## Engine controls and complete bank

All 18 authored Color/cutoff controls passed the original 512-value readback,
two-DSP memory mapping, zero-fault and cleanup checks. Their original WAV hashes
exactly repeat the frozen controls. At Color 0 and cutoff 127, the candidate
with the exploratory original source-unit conversion changes held spectral
error from 20.943 to 3.362 dB, while level error changes from -14.695 to +1.962 dB.
This is an improvement in that endpoint, with substantial residual error.

All 256 bank cases completed with identical preset inputs, resources, event
recipes and host tempos; seven duplicate pairs leave 249 independent
preset/reference pairs. No fitted gain, phase, pitch or delay was applied.

| Against frozen baseline | Full Color + source-unit overlay |
| --- | ---: |
| Byte-identical presets | 154 |
| Changed presets | 102 |
| Held level error improves / regresses | 38 / 64 |
| Held spectral error improves / regresses | 28 / 74 |
| Presets with samples meeting the clipping threshold, baseline / candidate | 35 / 34 |
| Samples meeting the clipping threshold, baseline / candidate | 36,645 / 34,247 |

These counts describe observations, not acceptance criteria. The added Color
processing changes 49 presets compared with the source-unit-only intervention;
the remaining changes against baseline belong to other parts of the factorial.
All full, attack, held and release results are retained, including regressions,
floors and undefined metrics. BodyROX is byte-identical in this intervention,
so its remaining level mismatch has a separate cause.

The bank launcher reached its 200-second limit after 194 completed cases.
Their hashes were preserved; the remaining 62 completed using the same binary
and overlay. No completed case was repeated or overwritten. The interrupted
setup for case 195 and both launcher failures are recorded separately.

## Cascading diagnostic defect

The first filter-word-unit intervention produced 18 byte-identical controls.
Source inspection found that its admission guard required
`ti2LevelCalibration`, an advanced-oscillator flag absent from these Classic
and noise controls. That null result did not test the intended intervention.

A separate six-cell diagnostic uses the imported Classic source-gain domain.
All six pass the original readback/mapping/fault checks. It changes native
quantization, but white-noise held level error remains about +2.9 dB. A common
filter-unit change therefore has not explained that error in this cohort.
The earlier invalid sandbox attempts remain recorded; they were not sound
measurements because the reference could not initialize its memory mappings.

The supported component correction remains available while its connected
source, filter and FM regressions are investigated. Neither aggregate
regression counts nor fewer rail samples establish the cause. No compensating
gain, limiter, preset exception or threshold relaxation was introduced.

## Independent FM consumer controls

Nine additional authored FM cells exactly repeat their original audio hashes,
with the same readback/mapping/fault checks. All three triangle-FM/no-dry-noise
controls remain byte-identical in the native candidate, providing an independent
null. Noise FM at Color 0 improves held spectral error from 22.201 to 6.387 dB
with dry Noise Volume 0, and from 21.249 to 3.723 dB with dry Noise Volume 127.
Color can affect FM even when its dry volume is zero, as the original controls
independently establish.

At Color 127 with dry noise muted, held spectral error instead increases from
7.289 to 7.639 dB. This regression remains explicit. The declared tests isolate
the Color correction from the dry-volume intervention in that cell, while the
native carrier/FM law, stochastic stream and scheduling still differ from the
original. No one of those alternatives has yet been proven to cause the
remaining error. The component correction is retained for further causal tests.

## Reproduction and remaining scope

Plugin-specific recipes are maintained in
`comparison/edm_round5_noise_word_stress.py`,
`comparison/edm_round5_noise_candidate.py`,
`comparison/edm_round5_noise_bank_summary.py` and
`comparison/edm_round5_noise_integration_summary.py`. They compose the pinned
DSP Lab mechanisms; the protected consumer pin is unchanged.

Private scalar reports and provenance are under
`private/edm-parity-round5-root/`; `noise-integration-summary.json` joins the
component, authored-control and bank evidence. Original firmware, coefficients,
tables and audio remain private. Owned overlay binaries, compiler scratch and
renders were removed after their scalar evidence was retained.

The engine overlay is restricted to static Color at 48 kHz. Dynamic Color,
other rates, idle/graph block cadence, reset/retrigger behavior and a
distributable coefficient-resource design remain unqualified. Existing
full-preset regressions also remain unresolved. No production DSP, device
installation, CPU qualification or parity acceptance follows from this study.
