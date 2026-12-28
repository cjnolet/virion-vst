# Ordinary Serial 4 balance correction

Imported ordinary Serial 4 patches with voice saturation Off previously selected
Filter 1 at balance 0 and the full cascade at every other static balance. This
omitted the intermediate Filter 1 output tap and the direct source contribution
to Filter 2 above center.

The correction uses the existing private balance curve and signed-word transfer.
Below center it combines a Filter 1 tap with the attenuated cascade; above center
it introduces source signal before Filter 2. The exact Filter 1-only endpoint
keeps its established Filter 2 history. Scalar, paired Unison, shared stereo and
cross-note processing use the same routing. The guard excludes Analog, Serial 6
including retained legacy metadata, unsupported saturation, absent balance data
and ordinary native-authored defaults. No gain, phase, voice-count, Patch field,
parameter ID or saved-state format changes.

## Reference controls

Frozen source baseline is `f8ab7fe4c243ee1261c2a1ad701f8c83887305ad`.
Reference is the calibrated stock OsTIrus TI2 software with the existing hashed
firmware, not physical TI2 hardware. Measurements use offset 0 with no fitted
gain, pitch, phase, delay or normalization.

Nine authored balance settings across three notes initially had held-level
errors up to 46.384 dB. The correction reduces their maximum absolute error to
0.081 dB. Eight independently declared settings, reversed filter types and lower
source level pass all 24 note cells against the unchanged 0.15 dB target; maximum
error is 0.079333 dB. Original repeated captures match exactly, with actual 512-value
readbacks, two memory mappings and zero emulator faults. Nine Hard controls
remain byte-identical; their existing level error remains unresolved.

The sandbox-memory pilot failed validity and is retained as invalid. The first
44.1 kHz native case rejected the inherited 48 kHz oscillator resource. That blocked
case is retained; these results establish 48 kHz controls, not44.1 kHz fidelity.

## Full-patch results and cascades

All 256 unchanged primary recipes were rendered:48kHz, block 256,288000 frames,
notes 48/55/60 at velocity 100, on 24000/off 168000, with factory BPM explicitly
provided as host tempo and all authored processing retained. Original bank audio
is reused with its verified provenance. Current candidate captures are fresh.

Sixteen presets change and 240 remain byte-identical. Eleven changed presets
improve held-spectrum error and five worsen it, including small differences.
There are no new near-full-scale presets; the existing 948 samples in LA BASS4FZ
remain. The operational indicator is `abs(sample)>=1-2**-15`, not a diagnosis of
the first faulty internal stage. Every attack, held, release and full-patch
result, including level, spectrum, DC and rail indicators, is retained in the
[scalar report](edm-round2-serial-balance.json).

| Preset | Held-spectrum error change |
| --- | ---: |
| SEBTRANCXM | −13.008 dB |
| BASE 15 XM | −10.443 dB |
| NoiseArpQR | −22.107 dB |
| ChillEP dt | +0.825 dB |
| A-Bass UXS | +0.607 dB |

The regressions were investigated with fresh canonical singleton controls,
FX/Unison/ARP interventions and static-effect isolation. A-Bass improves dry
from 21.761 to 12.901 dB spectral error, but worsens with isolated delay from 7.425
to 8.354 dB. This narrows a downstream delay investigation; it does not establish
its complete transfer law. ChillEP's dry level deficit largely disappears in
the single-lane control, motivating a separate free-phase Unison investigation.
Those companion candidates remain experimental and are not part of this fix.
No compensating gain, limiter, preset exception or relaxed threshold is used.

## Validation and limits

The final source's 256 outputs exactly match the tested routing prototype.
`make all test -j2` and address/undefined-behavior sanitizer checks pass. Tests
add literal routing and guard controls plus 20 imported serial contexts across
four dispatch policies, held balance edits, panic and allocation checks. The
existing native state/import/portable tests also pass.

Original dynamic control history is not established by the static response
cohort. High-Unison reference allocation, other filter/saturation paths,
remaining source/effect differences, listening acceptance and MPC SDK/device
qualification remain separate questions. No universal sonic-equivalence or
hardware-performance claim follows from this correction.

## Subsequent main integration

The user requested publication of the tested serial/Classic-delay source changes
and these bounded findings. Unison experiments remain outside the runtime changes.
All historical regressions and remaining parity limitations above are retained;
this integration does not install or restart a device.
