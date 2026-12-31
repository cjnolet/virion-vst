# Native Analog Boost integration

Original Character Amount/Tune are authoritative integer0–127 controls at
Single ordinals225/226. The existing MPC parameter IDs4242/4243 and compact
aliases remain unchanged. Assigned Soft Knob destinations85/86 now reach those
same controls. Percent/Hz automation needs remapping to the native range.

Three hidden records append at canonical6500–6502: `ti2CharacterRawValid`,
`ti2CharacterAmountRaw`, and `ti2CharacterTuneRaw`, under `effects.`. They use
the existing hidden-state mechanism and consume no new MPC control slots.
There are6503 canonical values,1058 Patch fields and543 TI playback metadata
records. The grouped MPC profile still advertises2072 slots. Dense/sparse state
supports the complete group; legacy states omit it, while partial groups reject
atomically. Physical Amount/Tune fields are migration/display carriers.

For selector0, ordinary Effects processing now runs the recovered
`analog_boost_word::Owner`. It computes coefficients from the original curves
and uses the original signed24/Q22 first-order stereo kernel. The previous
nearest-grid processor cannot serve an authored native control. Native Amount0
retains the original one-visit guard and histories; live edits and routine
settings refreshes do not clear them. The retained Virion Character bypass
flag does not disable native Analog Boost.

The recovered MAIN word graph places Character after the part's post-watch
delay/reverb section and before its tail/output owner. The native floating bus
uses that relative position. The old grid path retains its explicit legacy
placement. Tests compare the native result with a final word processor after
chorus, delay and reverb, including their tails. The other effects and the
existing Patch Volume path retain their independent qualification limits.

## Resource and adapter boundary

The private1051-byte `ti2-analog-boost-word.bin` contains the original high-pass
curve, rate contexts, shape neighborhood and Tune anchors. Both wrappers load
it before patch admission. CLI loading uses `--ti2-analog-boost-word`; MPC
packaging uses the flag of the same name. The old `--ti2-analog-boost` grid is
an explicit legacy resource and cannot satisfy native admission. Nothing runs
firmware in production.

Native wet playback requires this resource,44100 or48000 Hz, and a supported
effect profile. Ordinary and expanded buses dispatch the same recovered owner;
the research profile remains unsupported. Incompatible patch/profile/rate edits preserve the active
patch. Resources cannot be removed while a native owner is retained. Direct
Effects callers fail closed instead of returning dry audio or another model.
A fresh Amount0 owner can remain dry without the resource. MPC and desktop use
their48k core plus host-rate conversion when the resource is installed.

While active, the floating adapter quantizes its input to signed24, uses the
recovered processor, and decodes by8388608. The original inactive guard preserves
the floating input exactly. Its coefficient clock is a continuous64-frame
native adapter policy, independent of callback partitions and note activity.
This is **not qualification of the original MAIN scheduler**, fractional control
service, owner allocation, selector/program lifecycle or fades. Other Character
selectors have no newly qualified native processor from this change. Full
post-effects Patch Volume and whole-patch TI2 equivalence remain open.

## Verification

The original instruction differential passes302140 coefficient cases
(1208560 words),133118 receiver words and1089536 retained-vector/state words
with maximum error0, in both optimized and UBSan runs. Its MMU/fault gate passes.
These are component comparisons, not full-preset or hardware measurements.

Native tests cover all256 Amount/Tune input positions, original bytes, sparse
and dense state, legacy migration, incomplete/invalid state rejection, both
native rates, histories, reset/copy, callback partitions, worker resources,
effect ordering in both buses, bypass metadata, allocation-free service and atomic admission.
CLI tests cover actual resource loading, audible wet/dry distinction, split
blocks, missing/malformed resources, profiles, rates and output preservation.
The desktop Content-loader test independently checks the resource filename,
native admission/audio, core-rate policy and malformed-file rejection.

The MPC suite checks all input positions through the actual adapter and state
mirrors. The41 native skin tests pass. Desktop validation builds ARM64+x86_64,
runs Steinberg's validator, and hosts MIDI/audio/automation/state at44100,
48000 and96000 host rates. That existing hosted cohort exercises core/EQ; it
does not automate new Character descriptors or qualify the full EDM catalog.

See the public [validation receipt](../validation/ti2-native-analog-boost.json)
for final-source hashes and scope. Private receipts retain the extracted
resource hash, compiler output and failed attempts. Owned workspaces, binaries,
renders and test bundles are disposable and are removed after each run.

The strict frontend audit continues to fail. Character's selector and two raw
coordinates are exact bindings, but their complete mode/lifecycle/backend
contract remains unqualified. See the [remaining native mapping work](ti2-native-control-mapping.md).


## Main integration

The merge preserves main's expanded MPC effect default and native distortion,
EQ and Phaser dispatch. Expanded FX skips its generic Character0 transfer for
native raw controls and invokes the recovered owner after part delay/reverb,
before the optional Atomizer extension. The legacy grid is excluded from that
native route. Ordinary/expanded ordering and both imported/authored settings
are checked against the same final native processor. The earlier validation
receipt describes the pre-merge profile contract; the
[main integration receipt](../validation/ti2-native-analog-boost-main-merge.json)
records the combined sources and checks.
