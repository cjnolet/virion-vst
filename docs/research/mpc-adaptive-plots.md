# Adaptive MPC plots

Build the experimental skin with `scripts/build_mpc.py --sdk "$SDK" --target all --adaptive-plot-paths`
and the oscillator and wave resources described in [Building Virion](../build.md).
This option is for the grouped MPC skin. The standard build continues to use native curve cells.

- FILTER and MAIN use packed linear and quadratic paths. The worker checks
  the fit between source samples, uses a nominal 1.5 logical-pixel filter
  tolerance, and can relax it when the bounded viewport would otherwise
  overflow. Preview and detail share two banks. A complete hidden bank
  arrives before the selector switches it into view.
- The active wavetable overlay uses the same packed representation at
  half-pixel tolerance. It keeps the two periods separate and the existing
  baked reference surface. Classic and HyperSaw retain their native cells,
  which preserve the sharp detail without the extra Path tiles seen in the
  half-pixel comparison.
- Each LFO reads one of the precomputed outlines rendered from the existing
  native waveform preview. Frequency controls leave these fixed-cycle
  waveforms alone. The six envelope views retain their single native ADSFR
  widget and use the existing bipolar slope with tab-scoped bindings.
- A short lease prioritizes the graph a user touches. Changes outside that
  scope are refreshed after the lease expires. The MPC SDK documents
  tab-scoped handles and control actions. Passive tab activation has no
  documented plugin callback, so the worker retains an automatic fallback.
  Knob changes and audio travel through their existing paths. The time
  between edited plot transfers adapts to the number of staged updates.

Paths use transient, readonly visual outputs. The sparse grouped profile
leaves obsolete visual slots vacant, preserving the preceding compact
profile's control indices and Q-Link map. The standard profile keeps its
original format. Canonical parameters and preset encoding are shared.

## Local comparison

The source baseline is `7d856761315c9a90d1ade9c3e9dd738fbaf9b779`. Both skins
used the same reference overlays and the same local oscillator,
filter, envelope, and factory resources.

| Resource | Scalar | Adaptive |
| --- | ---: | ---: |
| Filter curve widgets across MAIN and FILTER | 192 | 96 |
| Active wavetable highlight widgets across MAIN and OSC | 288 | 48 |
| LFO trace widgets | 64 | 2 |
| Native ADSFR envelope widgets | 6 | 6 |
| Bound MPC parameters | 1,950 | 1,439 |
| Advertised positions | 1,950 | 1,979 |
| Filter callbacks in the eight-edit native host comparison | 860 | 95 |

The native comparison uses 48 kHz, 128-frame blocks, and the same eight
cutoff/resonance settings in both profiles. It measures callback traffic
through the real VST adapter, without measuring rendering time on the MPC.
The same comparison produced bit-identical stereo PCM for Init and all
256 EDM presets, with identical native patch settings and stored Soft Knob
names. The live-edit project snapshots matched byte for byte.
The SDK host test passed all 19 checks, including byte-identical re-save.
All 546 warnings were unnamed vacant host positions, including the six
pre-existing insert-switch positions.

Before a hardware rollout, verify the open Path stroke, sharp resonance
peaks, wavetable highlights, envelope touch editing, and tab opening times
on the MPC. The adaptive profile remains opt-in.
