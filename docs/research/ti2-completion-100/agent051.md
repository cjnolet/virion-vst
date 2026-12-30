# Agent051: remaining original LFO waveforms

Baseline staged tree: `effe872f7cd04ddda3946fb58fa86b49db12e658`.
This extends the original word-source owner with saw P4F4EB, sample-and-hold
P4F549, smooth random P4F55C and custom P4F579. Together with the previously
qualified sine, triangle and square callbacks, all seven callback bodies are
implemented. These are recovered fixed-point routines, never floating LFO or
captured-output substitutions.

## Behavior and ownership

Saw retains its original three contour branches, including the P1CC inverse
curve, the nonlinear negative-contour exponential path and the positive-contour
scaled transfer. Sample-and-hold consumes the actual pre-offset accumulator
extension status and its old-phase threshold before sampling shared X4C000.
Smooth random retains its endpoint, slope-correction and interpolation histories;
its noise half-word must remain fractional until the original slope transfer.
Custom waves use the actual two-word Y40002 records and interpolated X-memory
atlas, with the original contour-zero special value and output halving.

`lfo_words::SourceContext{noise4C000}` supplies the original shared noise word.
The random callbacks require this context even when a particular visit would
retain its old sample. No separate seed, generator, per-voice random clock or
new noise sequence is introduced. Normal service captures the original ADD's
bit5 before applying the phase offset; envelope service explicitly clears it.
Initialization uses the real note-source Y1, with bit5 forced only on the
original retrigger branch. Clock retrigger also forces bit5, then the normal
clock path clears the rate-correction history at P30F. Dispatch accepts the
original X1 history word, so smooth random does not accidentally receive the
unconditional flags overwrite appropriate to the deterministic callbacks.

`lfo_clock::ServiceInput` appends an optional, value-owned `source` publication.
The canonical shared and physical owners already pass this context by value;
ordinary physical visits can use the same explicit `ClockInputs` even with
clock division zero. `initializeLfos` and `ControlOwner::initialize` append an
optional source-context argument after the existing shared-initialization
argument. Existing deterministic callers retain their signatures and behavior.
Missing context/resources and invalid atlas indices reject transactionally,
including rollback of every staged physical and shared lane.

The common phase owner additionally wraps its ASL/ADD result to the original
56-bit accumulator before 24-bit saturation. A new exact boundary comparison
found the previous envelope path returned negative saturation where the original
wrapped and returned positive saturation. The correction uses DSP Lab's existing
masked `sign_extend(...,56)`; it changes no thresholds or input fixtures.

## Private resource version4

The authenticated extractor emits `VirionLfoWords 4`: the existing 129 sine and
110 exponential words, five P1CC inverse words, 64 two-word custom records and
21,438 contiguous X atlas words at 40000..453BD. All values remain signed24.
The loader stages the complete resource, rejects malformed/trailing data and
publishes only on success. Loading may allocate; callback processing and
initialization allocate nothing. Version3 still loads for existing deterministic
sources, but cannot silently supply the newly required curves or atlas.
Descriptor custom IDs outside 0..63 remain explicit unavailable inputs. The
actual ordinary receiver cohort covers raw waveform selectors0..67; raw68's
sentinel/out-of-atlas behavior is not qualified as a valid custom waveform.

The new `recover(memory)` extractor entrypoint accepts the existing authenticated
firmware-reconstruction result, avoiding a second parser. Its command-stream
entrypoint retains the existing exact loader-stream hash check. Firmware,
extracted tables, seeds and original audio are never committed.

## Qualification

`research/check_lfo_remaining_waves.py` uses the pinned published DSP Lab
`69f0dfbd2f60086074c1f6837e28a5ae7e06eb76`. Its maintained invocation accepts
`--firmware`, `--original-source`, `--original-build` and `--output`; the optional
`--original-only` skips unchanged native gates during a focused firmware followup.
The original oracle reads the freshly extracted version4 file through the actual
runtime loader. Firmware SHA256 is
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.

O2 and UBSan each compare **13,812,736 original words with zero error**, seed
480051 and no tolerance, fitted gain or alignment:

- 131,072 ordinary, clocked and shared-descriptor source visits across all seven
  callbacks, 64 custom records, six state words and A1/B1. This includes supplied
  continuing histories, fractional rates/offsets, shifts0..7, contour boundaries
  and extreme positive/negative accumulator-wrap cases.
- 32,768 original unshared, clocked and positive-shared initializers, including
  fractional note/keyfollow inputs, all flag bits, mode boundaries, old/new
  histories and both physical/peer rows.
- 8,192 persistent P4F701 global visits with all seven callbacks, canonical
  part snapshots, countdown gates, resets, active/retained parts and six caches.
- 8,192 continued physical visits in256 scenarios after actual original rate,
  waveform, phase and clock receivers, P359/P360/P376 initialization and shared
  scheduling. Mid-history waveform changes include the custom atlas; all
  physical/peer LFO state words, part words and actual Y7..YD are compared.
  Envelope states are the independently qualified seeds from the earlier owner
  checker, not a new claim about complete note admission or voice rendering.

Native O2/UBSan gates pass for the new waveform/context/atlas suite and the
existing word-source, clock-owner and full source-owner suites. They cover
missing/invalid contexts, retained samples, envelope crossing suppression,
initialization status, late-lane peer rollback, legacy resource compatibility,
56-bit wrap and4,096 allocation-tracked mixed callback/clock/initialization
iterations with zero allocations. Each original instruction checker has its own
successful MMU-backed DSP memory setup and no stderr diagnostics; this is a
single-DSP component oracle, not a complete two-DSP OsTIrus playback capture.

Retained failure evidence includes the initial invalid sandbox MMU run, a
smooth-random half-word precision counterexample, an extractor range extending
past the actual atlas, and the valid original56-bit envelope-wrap counterexample.
The final source passes all gates after those causes are corrected. All temporary
binaries, seed images and extracted resources were removed by DSP Lab workspaces;
no audio was generated. Scalar/provenance receipts are retained in the private
agent051 directory and the public validation summary.

Automatic shared-noise publication/transport, the complete matrix and renderer,
full Single preset sound parity and MPC hardware cost remain separate work.
No commit, push, plugin installation, device access or host restart occurred.
