# Imported Classic Chorus: correction and remaining cascades

The local Expanded imported Classic Chorus path now ignores A104's secondary
tap, matching the recovered Classic producer/consumer contract. Native-authored,
research and other chorus algorithms retain their existing behaviour. A separate
negative Rotary random-cell conversion bug uncovered by sanitizers is also fixed;
hashes, seeds, phase and gain are unchanged.

Both fixes pass the 720-pair optimized and sanitizer regression, including live
edits, reset, tails and nonvacuity. The frozen full-preset evaluation then renders
300 eligible occurrences (256 EDM and 44 user presets), baseline first and
candidate second, at 48 kHz, 256-frame blocks and 262,144 frames per capture.
Every baseline matches its prior whole WAV, raw float32 and full probe anchor,
including the separately verified resource-version bridges. All 47 strict nulls
and 160 zero-authored-Mix rows are exactly unchanged. All 93 authored-wet Classic
rows change. Zero authored Mix was tested rather than assumed to imply a null.

| Full-window PCM24 observation | Baseline | Corrected |
| --- | ---: | ---: |
| Near-rail samples | 156,892 | 154,439 |
| Occurrences with near-rails | 59 | 59 |
| BsDo3Notes near-rails | 1,600 | 360 |
| SEBTRANCXM near-rails | 1,842 | 780 |
| Hymn near-rails | 225 | 16 |
| CXS SQ2 near-rails | 406 | 310 |

No previously rail-free occurrence gains full-window near-rails. Four existing
cases worsen: both PressureKS occurrences increase by 117 samples, BassLeadBB
by 24 and E.D.M UXS by eight. These results are retained for tracing through
Chorus and downstream stages; removing an incorrect tap does not establish
that the remaining wet algorithm, mixing law or downstream processing is right.

Dee Pad BC's original-relative full level deficit improves from 8.598 to
6.703 dB, and ES MoogWar's from 10.637 to 8.949 dB. Other cases worsen:
303Friends' absolute level error increases by 3.448 dB and Android's by
1.570 dB. Using 0.3 dB only as a reporting flag, 23 full-window absolute level
errors improve and 44 worsen; held-window counts are 28 and 45. All outcomes
remain included. Eleven full-window and 24 held-window deficits exceeding
12 dB remain, so this correction does **not** resolve all quiet presets.

The complete [1,200 regional rows](../validation/classic104-bank-300-all-regions.csv)
and [compact validation](../validation/classic104-bank-300.json) distinguish
PCM24 and raw float32 counts. Raw output is observed after the Engine output
clamp; these counts do not establish internal headroom or locate a faulty stage.
Original context contains retained regional PCM24 statistics, not new reference
audio or band comparisons. No fitted gain, alignment or waveform SNR is claimed.
The Rotary random waveform is not exercised by this preset cohort, so its
sanitizer tests remain separate evidence.

All owned case audio, workspaces and both renderers were removed after retaining
scalar evidence and provenance. Source and regressions remain local. Hardware
deadline, listening, main integration and installation acceptance are separate.
