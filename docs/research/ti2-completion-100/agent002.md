# Agent 002: fixed Character topology and original control contract

Actual agent identity: `/root/agent002_character`, based on `86c8168`.
This task recovered and implemented the fixed-profile graph/control extractor
and typed topology contract. It does **not** complete the Character audio
processor or enable any native approximation.

## Original firmware recovery

`research/extract_character_profiles.py` reads the user's TI2 firmware through
the existing verified container/loader extractor. It checks the Character
receiver, nine-way dispatch, original registration wrappers, stereo ports,
known node arities, bounded termination and expected stage topology. Unknown or
changed nodes fail explicitly. Extracted node arguments and fixed control words
are emitted only to a caller-selected private recipe file; no coefficient grid,
firmware image or sampled resource is included in source.

The recovered topology is:

| Selector | Original profile | Stereo processing chain |
|---|---|---|
| 1 | Vintage 1 | scaled biquad → ordinary biquad |
| 2 | Vintage 2 | scaled biquad → first-order filter |
| 4 | Pad Opener | three scaled biquads |
| 5 | Lead Enhancer | two scaled biquads → first-order filter |
| 6 | Bass Enhancer | three scaled biquads → gain |

Every fixed template omits both Character Amount and Character Tune. This is
derived from the complete parsed node arguments, not a no-op setter observation.
The original coefficient generators still depend on sample-rate state and
firmware lookup tables. `ti2_character_profiles.hpp` exposes the bounded typed
topology and rejects all other selectors. Its kernel names preserve distinct
original implementations; they are not interchangeable generic filter choices.

## Fresh OsTIrus controls

The current optional `comparison/reference/render.cpp` was rebuilt against the
retained OsTIrus/Gearmulator libraries without modifying them. Fresh 44.1/48 kHz
calibration passes the tuning and two-MMU/zero-fault gates. The new
`comparison/ti2_character_fixed_probe.py` then runs the original TI2 firmware at
48 kHz: two waveform controls, five fixed profiles and three Amount/Tune pairs
`(0,0)`, `(64,64)`, `(127,127)`, plus one dry control per waveform—32 renders.
Each condition renders 163,840 frames in 256-frame callbacks using the existing
declared control timeline, source levels and no fitting or normalization.

All initial and final 512-byte program readbacks match. Every capture has two
DSP MMU mappings, zero emulator faults, finite non-silent output and the expected
geometry. Complete audio buffers for each fixed profile are bit-identical across
all three Amount/Tune pairs. All ten profile/waveform combinations differ from
their dry control in the steady region. This supports fixed-profile behavior;
it is not evidence of native sound equivalence or every original lifecycle.

The existing TI control-capture helper gains an optional `final_readback=False`
keyword so this probe can require final readback without changing older recipes.
Five synthetic extraction/corruption checks, standalone C++17/O2 topology checks
and UBSan topology checks pass. The actual private firmware extraction also
passes and produces all five profiles and 14 stereo processing stages,
including Bass Enhancer's gain stage.

## Next implementation boundaries

The fixed-profile coefficient generator nodes are original `5AAAD`, `595BD`
and their completion routes, with a separate first-order route at `594A8`.
The scaled biquad consumer starts at `59725`, the ordinary biquad at `596A1`,
and the first-order consumer at `59525`. The scaled consumer includes explicit
feedforward/history shifts and per-vector arithmetic that must be preserved;
neither a generic floating biquad nor a guessed Q22 substitution qualifies.
Reusable kernels belong in DSP Lab with explicit arithmetic policy and original
word/state differential tests. Native float ingress, graph initialization,
reset/automation and complete signal-chain placement remain separate gates.
Stereo Widener, Analog Boost and Cabinet are not implemented by this task.

The private recipe, scalar controls and command/input/source hashes are under
`private/ti2-completion-100/agent002/`. An initial rejected calibration CLI flag
is preserved as a setup failure; the successful run uses the existing strict
calibration API without waiving its MMU requirement. Owned render audio,
readbacks, builds, temporary dependency files and Python caches were removed.
The extracted fixed-profile recipe is retained as the input for subsequent
coefficient/kernel tasks. No plugin/device installation, restart or push occurs.
