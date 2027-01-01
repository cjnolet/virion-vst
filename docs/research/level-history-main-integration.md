# Imported effects and running-history integration

This integration carries the retained level/saturation, modulation receiver,
Classic Delay bandwidth, Expanded BP, Classic Chorus/Phaser ordering and guarded
Room admission/Send-history corrections onto newer main. It also preserves
already-running Classic Chorus history at zero Mix. It keeps main's native
Distortion and Character owners, native EQ controls, resource rejection,
filter-bank ordering and current wrapper/state bindings.

The [integration receipt](../validation/level-history-main-integration.json)
records the final source and functional checks. Those checks are distinct from
the older frozen-source [R1 bank replay](joint-r1-preset-parity.md) and
[R2 Chorus-history replay](classic-chorus-running-zero-bank300.md). Their retained
300-preset measurements have not been rerun against this newer combined main.

## Remaining sound differences

The R1 cohort reduced total raw near-rail observations from 154,441 to 134,154,
while increasing the number of affected presets from 59 to 66. Six presets
remained more than 12 dB below their retained original level. R2 reproduced
299 of 300 presets exactly; The Matrix changed, including a 1.020485 dB
worsening of its tail-level error, without added rail observations. These
regressions remain visible; this integration is not a complete clipping,
quiet-preset or TI2 sonic-parity fix.

The confirmed [multi-writer Patch Volume consumer gap](patch-volume-consumer-gap.md)
is not implemented here. A per-voice VCA, arbitrary compensation gain or limiter
would not resolve that ownership issue. No such workaround is enabled.

Archived S1 output-store, Saw notification, velocity/Patch Volume and other
candidate patches remain unapplied. Their historical source contexts and tests
are reproduction material, not qualification of the default path. The Saw
Engine-only fixture lives under `research/candidates/`; the optional Saw value
API does not activate that Engine candidate.

## Functional checks and open MPC failures

The 27 selected native regressions pass. The Apple Silicon VST3 builds and
passes Steinberg validation plus MIDI, control, state, representative EDM,
native EQ and native Phaser host checks. The MPC native library builds, and
its grouped standalone parameter profile passes 19 SDK host checks with six
unnamed-slot warnings. Skin, catalog and alias checks pass.

The broader MPC adapter and Engine Thread suites are **not passing**. Clean
main and the integration both reproduce the queued-menu save/recall mismatch
for Oscillator Volume/`analogDriveRaw`, and both fail the direct/worker Arp105
comparison. Baseline per-sample worker deltas were not captured; a common
failing assertion does not prove all audio is unchanged. The full internal
parameter view also fails generic UI/readback persistence checks; it is
distinct from the passing standalone profile.

A stale held-note Detune assertion was corrected to the newer native raw-byte
coordinate and its exact cents projection. No audio comparison tolerance was
relaxed. One earlier adapter run failed amplitude-velocity readback; later
diagnostic runs passed that point. That initial observation is retained and
is not claimed independently resolved. Consequently this is a bounded source
integration, not a fully qualified MPC release.

Reference captures, firmware and resource payloads remain private. Functional
wrapper checks do not establish listening acceptance, hardware callback
performance or complete original signal-chain equivalence. No device install
or restart accompanies this integration.
