# Full Virus TI control coverage

The target is a native engine and Open MPC skin covering every TI2 Single-mode
capability except those requiring external audio input. Multi mode and part
routing are intentionally excluded: users can load separate Virion instances
for different patches. Polyphony and Unison within a patch remain in scope.
The current engine does **not** yet meet this Single-mode target. See the
[current capability checkpoint](research/ti2-capability-completion.md).

## Reference inventory

[`virus-ti-control-inventory.json`](virus-ti-control-inventory.json) retains every
description from the locally available Gearmulator TI parameter reference:

- 654 named descriptions, including mode-specific aliases.
- 600 distinct page/index addresses.
- 448 descriptions marked public by that reference.
- All remaining system, non-public, backup, controller and metadata descriptions
  are retained for explicit disposition, rather than silently discarded.

These numbers describe this reference file. They are not a claim of 654 independent
physical knobs, nor proof that the reference documents every TI hardware behavior.
The inventory records its source path and SHA-256. The existing TI protocol source
citations are in [`virus-sysex.md`](virus-sysex.md#verification-and-provenance).
No firmware, waveforms or reference DSP implementation is included in the inventory.

Every inventory entry has separate engine and skin coverage records. Coverage starts
unverified until a per-control behavioral test and skin binding evidence exist.
The initial zero verified count means that this new full-coverage audit has not
certified any controls; it does **not** mean the existing native synth has no working
controls. A parameter name, saved raw byte, generic knob, or saw fallback does not
establish implementation of the original function.

## Known engine gaps

This table records an earlier implementation assessment and is not current
per-control certification. In particular, resource-backed HyperSaw, Wave PWM,
grain/formant, LFO3 and the six-slot matrix now exist. Use the
[current checkpoint](research/ti2-capability-completion.md) for active work.
The inventory retains the complete reference, including explicitly excluded
Multi and external-input controls; retention does not make them requirements.

| Area | Current native engine | Work needed for the requested target |
| --- | --- | --- |
| Oscillators | Analytic sine/saw/pulse/triangle, native spectral morph and sampled wavetable playback | HyperSaw, Wave PWM, grain/formant variants, complete oscillator-specific modes, sync/FM choices, keyfollow and phase behavior |
| Wave resources | User-supplied local resources; not bundled | Complete resource loading, identity/selection and mode-specific interpolation validation |
| Voice/common | 16 native voices; Poly, Mono 1–4, Hold; mono legato/retrigger; portable poly/mono portamento; unison, bend, velocity, pan | Exact TI2 glide timing/curve, poly glide allocation and undocumented key-mode edge behavior; bend scales/ranges, punch, phase and complete per-oscillator behavior |
| Filters | Native multimode serial/parallel filters | Full routing including split behavior, analog variants, saturation modes, independent modulation/keyfollow and link semantics |
| Envelopes | Four native ADSR envelopes; optional recovered amplitude-stage resource | Sustain-time/slope behavior across the required envelopes, complete raw-control transfer functions and modulation behavior |
| LFOs | Two native LFOs with basic shape/rate/sync | LFO 3, complete shape sets, symmetry, envelope modes, trigger/keyfollow, phase, fade and dedicated destinations |
| Modulation | 32 internal native routes, limited source/destination enumerations | The TI's six slots with three destinations each, full source/destination lists, dedicated routes and amount semantics; 32 native routes alone do not establish equivalence |
| Effects | Native chorus, ping-pong delay, reverb and tanh distortion | All TI chorus/delay/reverb types, phaser, character/EQ, distortion/saturation variants and their individual controls |
| Audio input | No complete external audio-input workflow | Intentionally outside the compatibility target, including vocoder, follower, external FM/ring inputs and Atomizer's input workflow |
| Arpeggiator | Modes, optional factory patterns and 32 editable user steps in the core | Full 32-step skin with independent length/velocity/enable; all clock, factory-pattern and mode semantics validated |
| Single/global/controller | Single-patch native engine and subset of MIDI controllers | Complete required Single-mode controller behavior and meaningful host equivalents; Multi mode and part routing are excluded and handled with separate instances |
| MPC adapter | Experimental native-engine wrapper, ARM32/ARM64 builds, 26 native skin pages and complete native-field bindings | Full TI engine coverage and bindings, plus MPC XL hardware validation |

Existing approximation details and limitations are documented in
[`engine.md`](engine.md) and [`virus-sysex.md`](virus-sysex.md).

## Screen and navigation contract

The local MPC Plugin SDK documents a 1280 × 800 display, with plugin content
at screen `(0, 110)` and size **1280 × 628**. The host owns the surrounding
header and function-key region. Layouts must fit the content area without
stretching the generated concept art or drawing fake preset/navigation controls
over MPC's own chrome. Physical-device verification remains required.

The native MPC Main page uses the three preset-assigned TI Soft Knobs and
shows the three oscillator waveforms, mixer, two filter control pairs and
read-only envelope previews. The old macro parameters retain their saved
values and automation. OSC has an editor for each oscillator. MOD shows the
six original slots with three destination and amount pairs per slot. The
Soft Knobs and matrix use the native sound controls where a mapping exists.
Original controller assignments that need a missing route or audio model
remain visible with their preset labels. Required Single-mode system controls need explicit pages or meaningful host
equivalents. Multi-only controls are outside scope; required controls must not disappear merely because the original concept had seven
screens. Four-Q-Link banks and the XL's larger knob arrangement require valid
per-page mappings. The SDK allows up to 32 tabs and 8 sub-tabs per function key;
an internal view selector can provide additional panels where necessary.

The experimental [MPC plugin](../mpc/Virion/README.md) has an actual `TUI.json`,
Q-Link maps and buildable binaries. This checkpoint binds all 520 serializable
native engine fields, with 202 editable parameters. It does
**not** yet implement every required TI2 Single-mode capability. The native skin
builds 16 pages in six sections, including LFO and 32-step editing. Single-mode
completion remains blocked; a working native plugin is a separate milestone.

## Completion gate

Regenerate the factual inventory from a separately obtained reference:

```sh
python3 scripts/audit_ti_controls.py \
  --source /path/to/parameterDescriptions_TI.json \
  --output docs/virus-ti-control-inventory.json
python3 tests/ti_control_audit_test.py
```

Once implementation evidence exists, pass a coverage JSON keyed by the exact
inventory IDs. Each entry must have separate `engine` and `skin` objects with
`status: "verified"` and nonempty `evidence` lists. Evidence should identify
reviewable tests and bindings; the tool does not itself prove those claims.

```sh
python3 scripts/audit_ti_controls.py \
  --source /path/to/parameterDescriptions_TI.json \
  --coverage /path/to/reviewed-coverage.json \
  --output build/ti-control-coverage.json \
  --require-complete
```

The existing `--require-complete` flag checks the full reference inventory,
including excluded Multi/input entries. It is a stricter diagnostic than the
Single-mode product target until reviewed scope dispositions are incorporated
into the audit. Do not mark an excluded control as implemented to satisfy it.

`--require-complete` exits 2 until every listed description has engine and skin
evidence. Unknown coverage IDs and duplicate description identities are errors.
Mode-specific aliases at shared addresses remain separate requirements.

Before claiming full support, each control needs range/default/state/automation
checks and the appropriate audible, MIDI, routing or host-equivalence behavior
test. A complete package also needs ARM64 validation, native host simulator
checks, exact geometry/touch-target checks and an MPC XL OS 3.11 hardware test.
Functional coverage and TI sound equivalence are separate claims; parameter
coverage alone does not prove sound equivalence or adequate MPC CPU performance.
