# Classic Chorus running-zero history correction

An already-running recovered Classic Chorus now continues its phase and ring service when Mix settles at zero. The correction changes only two admission predicates. It preserves the first-nonzero startup guard, cold zero-Mix skipping, explicit bypass/reset and the existing DSP math/controls.

The local original allocated-state gate supports this continued service; it is not evidence for removing the separate startup guard. The dedicated native history tests passed optimized and sanitizer profiles, including wet → zero → wet, cold zero Mix and explicit bypass. Broader original MAIN startup scheduling remains unresolved.

## Incremental bank replay

The baseline is **frozen FINAL300 R1**, with its existing combined signal-chain corrections. This is not a comparison with original 2d/main or the preceding-current300 baseline used in the [R1 report](joint-r1-preset-parity.md).

One candidate build and 300 candidate captures reused the same 256 EDM and 44 user presets, resources, tempo and render geometry. There were no baseline rerenders or retries. All 53 source-proven unaffected controls reproduced exactly; 299 presets were byte-exact in both raw and PCM output. All parameter readback and finite-output checks passed.

Only **The Matrix (occurrence 198)** changed. Its Classic helper calls increase from **141,660 to 262,144**, consistent with preserving already-running zero-Mix service. That is a history/ownership result, not a measured CPU benefit.

| Region | R1 level error, dB | R2 level error, dB | Absolute error change, dB |
| --- | ---: | ---: | ---: |
| Full | +3.650683 | +3.643406 | -0.007276 |
| First | +19.888464 | +19.888464 | +0.000000 |
| Held | +3.329542 | +3.348832 | +0.019290 |
| Tail | -5.925329 | -6.945815 | +1.020485 |

Errors are native PCM regional level minus retained original regional level. A negative absolute-error change is closer in that scalar measurement. The full level improves slightly, while the held region worsens by **0.019290 dB** and the tail worsens by **1.020485 dB**. The tail regression is retained as an unresolved connected fidelity issue; it is not hidden by gain compensation or used alone to reject a source-supported lifetime correction.

All regional raw rail counts remain unchanged. The seven previously new PCM rail cases—Console, Mutastic, Airwave, EZPluck, ED209, Brutal and ME LOW—and the six very quiet cases—CLASSICARP, Chippy7 BC, BloopChat, 7th Sin QR, Sadness and Lift UXS—remain byte-exact to R1. This correction therefore does **not** cure those static clipping or quiet-preset gaps.

## Complete data and limits

The [summary JSON](../validation/classic-chorus-running-zero-bank300.json) retains every preset and regional delta. The [2,400-row regional CSV](../validation/classic-chorus-running-zero-bank300.csv) includes both arms’ level, peak, DC and raw/PCM rail statistics with original regional context. Occurrence numbers distinguish duplicate preset names. The prior R1 report/data remain unchanged.

This replay uses retained original regional PCM statistics only: no new original audio, waveform alignment, original spectral/SNR or fitted comparison was performed. It establishes the stated native controls, exact unaffected outputs and the observed history change; it does not establish whole-patch sonic parity, a static clipping fix, hardware callback performance, listening acceptance or release qualification.

All owned render audio, compiled candidate binaries and temporary environments were removed after scalar evidence was saved. Private evidence remains preserved.
