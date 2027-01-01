# Joint R1 preset parity replay

The replay completed all 300 cases with valid controls and finite output. It improves several missing-effect and level behaviors, but sonic parity is incomplete: clipping and very quiet patches remain, and some regional errors worsen.

The baseline is the **preceding measured current300 native replay**, already containing the earlier Classic104, Rotary and BP admission corrections. It is **not** a blanket before/after comparison with original 2d/main. The candidate combines Classic Chorus/Phaser/high-pass placement, late Cabinet, expanded native Room admission and qualified R1 Send-history handling. S1 is excluded.

The unchanged roster contains 256 EDM presets and 44 sampled user presets. Each case used the same resources, tempo and note recipe at 48 kHz, 256-frame blocks and 262,144 frames. One candidate build and 300 candidate captures were used; baselines were retained receipts, with no baseline rerender or favorable retry. All 12 previously measured R1 whole-output bridges and three prospective unaffected controls reproduced exactly. In total, 214 raw captures changed and 86 remained exact.

## Aggregate results

Full-capture raw near-rail observations changed from **154,441 to 134,154**, while the number of presets with any observations rose from **59 to 66**. Counts increased in 23 presets and decreased in 20. The retained original PCM context has 28 presets with observations; among the candidate's 66, 21 also have original observations and 45 do not. These different domains remain labeled in the data. A rail crossing does not identify the faulty stage, and authored saturation can be legitimate.

Absolute full-capture PCM level error moved closer to the original regional context in 133 cases, farther away in 81 and stayed equal in 86. These are arithmetic signs, including small rounding changes, rather than perceptual scores. Regional improvements never erase first/held/tail regressions.

## Cohort results and cascades

The earlier BP admission correction was already present in this replay's baseline. Its prior source qualification and mixed outcomes remain valid; the following table is the **new joint delta**, not a second measurement of BP admission alone. The BP model remains an approximation, not exact original word arithmetic.

| BP preset | Full level error, dB | Raw near-rail observations |
| --- | ---: | ---: |
| Shaven (160) | -5.443 → -2.550 | 0 → 0 |
| Plastio (166) | -4.672 → -4.627 | 0 → 0 |
| Droplet (170) | -7.492 → -7.053 | 0 → 0 |
| Atom (200) | -9.967 → -9.967 | 0 → 0 |
| Thalium (146) | -3.750 → -4.620 | 0 → 0 |

The Chorus/placement cohort shows useful joint changes without establishing single-stage attribution. PressureKS improves in full level and has fewer rail observations; Sadness and 7th Sin remain very quiet.

| Preset | Full level error, dB | Raw near-rail observations |
| --- | ---: | ---: |
| PressureKS (56) | -5.985 → -1.238 | 1,681 → 1,211 |
| BassLeadBB (37) | +0.130 → +0.096 | 32 → 33 |
| Sadness (137) | -14.441 → -12.846 | 0 → 0 |
| 7th Sin QR (176) | -16.302 → -15.617 | 0 → 0 |
| Lift   UXS (226) | -13.432 → -12.639 | 0 → 0 |

Room admission restores substantial missing held/tail energy in PlukSwl and DreamnPd. It also exposes overshoot in VerbPad and ES Emotion, and additional CXS rail observations. These connected errors remain active investigations; no compensation gain or preset exclusion was applied. Values below all use this report’s preceding-current300 baseline.

| Preset | Held level error, dB | Tail level error, dB |
| --- | ---: | ---: |
| PlukSwl1BC (16) | -25.615 → -1.625 | -37.829 → -2.726 |
| PlukSwl2BC (17) | -18.447 → +1.438 | -21.907 → +0.043 |
| DreamnPdBB (49) | -8.103 → -3.611 | -24.309 → -7.634 |
| VerbPad BC (150) | -15.993 → +8.203 | -35.201 → +3.296 |
| ES Emotion (163) | -10.254 → +12.823 | -31.755 → +11.593 |
| CXS SQ2 (244) | +0.150 → +0.292 | -2.962 → +2.053 |

R1 separately fixes ordinary-consistent Send target/history ownership, including fallback and re-entry. Its 12 static controls remain byte-exact to R0 and do not explain their static overshoot. DarksideKS occurrences 23/39 exercise actual native consumption after the target returns to zero: 1,440 consumed-history mismatches each, maximum delta 0.0446926. This is measured only when native Room actually runs.

## New PCM rail cases

Seven cases gain PCM near-rail observations from a zero-observation baseline. This is a separate PCM count from the raw summaries above.

| Preset | Candidate PCM observations | Original PCM context | Actual native Room visits |
| --- | ---: | ---: | ---: |
| Console KS (12) | 23 | 0 | 0 |
| MutasticBC (94) | 5 | 22 | 0 |
| Airwave (133) | 106 | 0 | 262,144 |
| EZPluck dt (183) | 45 | 0 | 262,144 |
| ED209 (196) | 7 | 0 | 0 |
| Brutal UXS (199) | 5 | 0 | 0 |
| ME LOW (224) | 105 | 0 | 0 |

Only Airwave and EZPluck ran native Room in this group. The other five did not; all seven select Classic Chorus type 1 with authored nonzero Mix. These observations define a shared causal cohort, not a proof that Room or Chorus alone is faulty. Mutastic has 22 original PCM observations, so a newly observed native rail case is not automatically an additional source defect.

## Remaining causal priorities

Exactly six presets are more than 12 dB below the retained original full-capture level: CLASSICARP, Chippy7 BC, BloopChat, 7th Sin QR, Sadness and Lift UXS. The table includes these and the next most negative cases:

| Preset | Candidate minus original regional level, dB |
| --- | ---: |
| CLASSICARP (236) | -20.532 |
| Chippy7 BC (46) | -16.529 |
| BloopChat (168) | -16.131 |
| 7th Sin QR (176) | -15.617 |
| Sadness (137) | -12.846 |
| Lift   UXS (226) | -12.639 |
| 303Friends (132) | -11.955 |
| Voxid   BC (97) | -11.637 |
| Clap    BB (125) | -9.987 |
| Atom (200) | -9.967 |

Large remaining candidate rail counts with **no** rail observations in the retained original context include:

| Preset | Candidate raw observations |
| --- | ---: |
| LA BASS4FZ (152) | 41,332 |
| Beam KS (41) | 9,276 |
| Beam KS (52) | 9,276 |
| ElectricKS (22) | 8,404 |
| Beatbox KS (74) | 7,552 |
| 3RD RUMBLE (219) | 2,673 |
| CHUNK O' (212) | 1,722 |
| Werkish2 (88) | 1,406 |
| Modern KS (91) | 1,085 |
| SEAPAD3 FZ (182) | 914 |

ES Emotion remains +12.470 dB high in full level and +12.823 dB in held level. VerbPad remains +4.652/+8.203 dB respectively. CXS SQ2 rises from 310 to 1,025 full rail observations; its original context has 26. These must remain visible alongside the recovered wet energy. Caller/seed/word behavior is still a causal branch, not an established cause or a reason to disable legitimate Room admission.

## Complete data and limits

All 300 presets and every regional regression are retained in the [summary JSON](../validation/joint-r1-preset-parity.json) and [2,400-row regional CSV](../validation/joint-r1-preset-parity.csv). The JSON explicitly lists every full-level regression, any-region level regression, raw/PCM regional rail increase, new PCM rail case and remaining rail preset. Occurrence numbers distinguish duplicate names.

Original comparisons use retained full/first/held/tail PCM statistics only. There is no new original-reference audio, waveform alignment, original spectral comparison, SNR or fitted metric. Native spectral summaries remain in the private evidence. Passing this replay establishes data/control validity and the stated exact bridges, not whole-patch sonic parity, hardware callback performance, listening acceptance or a release/package qualification.

All owned render audio, candidate binaries and temporary environments were removed after compact evidence was saved. Private resources and receipts remain preserved.
