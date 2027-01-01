# H600 clipping-cascade stage witness

This is the historical **1b53 → 80c9** Classic104/Rotary-UB comparison, with V6 resources. It does not qualify the current BP candidate. Both builds and all eight observed renders passed: each render exactly reproduced its own final-H600 WAV, float32 output and 18-field control readback before stage interpretation. All four baselines ran first.

| Preset occurrence | Native near-rail channel samples, baseline → joint | First detected changed boundary |
|---|---:|---|
| Pressure 56 (prior output duplicate 120) | 1,564 → 1,681 | Chorus egress |
| BassLead 37 | 8 → 32 | Chorus egress |
| E.D.M 197 | 2 → 10 | Chorus egress |
| CXS 244 control | 406 → 310 | Chorus egress |

The first detected change is chorus egress in full, first, held and tail apertures for all four patches. Earlier peaks, counts and diagnostic fingerprints show no difference, but equal finite fingerprints do not prove intermediate equality or clear existing TI2 mismatches.

Pressure's chorus peak rises from 1.236290 to 1.278958, followed by more Phaser endpoint-reference observations. BassLead and E.D.M have **lower** chorus peaks after the correction, yet more final Analog Boost endpoint-reference observations. CXS has much less chorus overshoot while some downstream endpoint counts rise and final output rails fall. Regional maxima are not matched-frame gain ratios; these results do not support blanket compensation.

All eight post-FX “first above one” markers are absent despite output near-rails. Word processors can reach their representable endpoints without exceeding one. The Q23 counters are explicitly **endpoint-reference hits**, including exactly −1 and +8388607/8388608; they are not over-range or universal fault counts. Voice/sum observations may legitimately exceed that reference. HP observations are scalar channel calls; other endpoints count stereo pairs or synthesis-voice calls.

Pressure's original context already contains 6,704 near-rails; BassLead and E.D.M contain zero, and CXS 26. A smaller or larger native rail count alone does not establish sonic parity. The correction remains available while the exposed Phaser/Analog Boost bounded-domain and original-input/Chorus fidelity questions are investigated. No gain fitting, limiter, exception or production change was made.

The [scalar CSV](../validation/classic-chorus-stage8.csv) contains all 25 stages, five apertures and both arms: 1,000 rows, with no audio/sample arrays. First-crossing zero context can mean unobserved or measured zero; enum order is not signal order, and conditional insert/HP ordering and untapped gaps remain explicit. Portable Room observations cover the current H-only implementation, not original TI2 Room parity.

Both owned binaries, the immutable-header archive and all eight disposable audio workspaces were removed. Resources, tools, maintained source and reference assets were preserved. No firmware, device or performance run occurred.
