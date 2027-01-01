# Cabinet matched-word characterization

The [CSV](../validation/cabinet-given-word-600x4.csv) contains all 600 retained cases and four factors (2,400 rows). It reports authored component inputs and retained scalar metrics, not fresh TI2 or full-preset captures. No factor is promoted or rejected by an aggregate score.

N is the current native float-coefficient path; C1 substitutes the recovered denominator; C2 substitutes the recovered coefficient set; W is the maintained signed-word reference. Error metrics compare each factor with W. W errors are zero by definition. Empty level-ratio cells are NULL when W is exactly silent. The -240 dBFS statistics floor does not measure attenuation.

At the initial control pair (6,62), ten static non-overrange impulse cases show only +0.000579 to +0.002514 dB C1-minus-N. This bounded coefficient substitution does not explain the approximately 16.5 dB retained full-preset deficit. Twenty few-LSB cases have exactly silent W; their floor-based ratios are omitted. Edited and endpoint cases remain separate.

Each case lasts eight visits. Changing N changes duration and edit times, so comparisons across N do not isolate a clock effect. The declared local shift is a native policy hypothesis, not recovered physical clock/bus scaling. Original placement remains supported; this export supplies no additional gain correction. No raw payloads, coefficient arrays, table arrays, sample-state vectors or private paths are included. The JSON lists source/resource hashes and remaining limits.

The optimized and sanitized launches each complete all 600 cases, with 205,440
measured frames per factor per launch. Their payload hashes and reduced metrics
match exactly. All finite, word-range, immediate-output, state/reset/copy and
allocation guards pass. The independent audit verifies input stability and
cleanup; both 45.24 MB payload sets, 1,200 arrays, binaries and workspaces are
removed. The [summary](../validation/cabinet-given-word-summary.json) retains the
declared inputs and limitations. No current kernel, gain, resource or stock
preset is changed by this characterization.
