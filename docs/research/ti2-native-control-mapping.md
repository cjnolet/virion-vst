# TI2 native control mapping checkpoint

The requested target is for every sound control to edit its original TI2
parameter and reach the corresponding reconstructed native processor. **This
target is not complete.** Original parameter storage, matching control names,
and successful state recall do not establish original DSP behavior.

## Original parameter identity and state

`Patch::ti2OriginalParameters` retains 512 canonical Single parameter bytes.
Ordinal ranges 0–127, 128–255, 256–383, and 384–511 correspond to wire pages
`0x70`, `0x71`, `0x6e`, and `0x6f`, respectively. Import retains the caller's
unmodified Single separately and applies the existing recovered v9/v10/v11
upgrade only to the canonical playback view. Shorter Singles have no complete
original-parameter block.

The block participates in semantic patch equality and full/sparse preset
serialization. Legacy presets without it load with original provenance absent.
MPC stores the block as hidden state without consuming additional control
aliases or changing the existing parameter indices.

`projectOriginalTI2Parameters` validates the complete seven-bit v12 block and
projects it without allocation. This still invokes the compatibility importer;
its Hz, time, and other portable carriers are not recovered DSP transfer laws.
The helper is not wired as an authoritative live editor. Existing portable
edits do not yet synchronize every original byte, so replaying the retained
block after such edits would overwrite changes. Complete live synchronization
and migration remain prerequisites for exposing it as the native editor.

## Envelope identities

| Envelope | Attack | Decay | Sustain | Slope | Release |
| --- | --- | --- | --- | --- | --- |
| Filter | 54 | 55 | 56 | 57 | 58 |
| Amplitude | 59 | 60 | 61 | 62 | 63 |
| Envelope 3 | 336 | 337 | 338 | 339 | 340 |
| Envelope 4 | 341 | 342 | 343 | 344 | 345 |

The existing exact-byte live binding table includes amplitude/filter ADSR and
now includes `filterEnvelopeSlope` at ordinal57. This identifies the receiver
coordinate; it does not qualify every source/matrix destination or automatically
connect wrappers to the complete original renderer.

Amplitude/filter ADSR controls now use integer0–127 coordinates on both MPC and
desktop. The shared setter updates the active raw controls, original-byte state
when present, and the compatibility carrier. Filter slope retains original
ordinal57 and amplitude slope retains ordinal62. MPC synchronizes its legacy
raw aliases in the same coordinate space and snapshots all ten original bytes.
The generated skin removes the old millisecond/percent suffixes for these
controls. Main and detail pages keep their existing shared parameter IDs.

The former MPC time range advertised0–30000ms, while its conversion saturated
at raw127 and read back as16383ms. That conversion is removed from the live
editor. Native ranges take priority over old normalized automation, as requested;
previous automation may need remapping. Legacy portable Patch data is converted
once on entering native envelope mode. That conversion is a migration of old
data, not a claim about original TI2 timing or Envelope3/4 processing.

Legacy MPC macro records remain stored but are now inert. Their former extra
cutoff, resonance, LFO, distortion, envelope and ambience transforms are removed
so they cannot override the authored native coordinates. These records are
distinct from the TI2's assigned Soft Knobs, which remain available.

## Remaining implementation blockers

- Inventory live MPC components, their indirect UI proxies and Q-Link targets,
  plus desktop controls. `skin-layout.json` alone does not enumerate every
  control; counting all TUI handle strings also includes inactive definitions
  and display components, so neither count certifies coverage.
- Keep mode-specific TI2 aliases tied to the same original byte. OSC3's combined
  original selector and the shared oscillator/effect coordinates cannot be
  represented by independent portable knobs without explicit ownership rules.
- Replace lossy inverse conversions. For example, two original Low EQ frequency
  steps share a displayed Hz value, and the legacy oscillator coarse fields
  include global transpose. Readback cannot reconstruct those identities.
- Rebind the remaining legacy frontend domains. The amplitude velocity editor,
  for example, is still a percentage carrier distinct from original raw188;
  the existence of its retained raw field does not make that editor native.
- Remove or explicitly migrate Virion sound controls with no direct TI2
  counterpart: shared legacy filter modulation controls, unison phase spread,
  expanded effects, software effect bypasses, and the extra synth-bus Atomizer
  controls. Do not silently assign them unrelated original bytes.
- Complete native consumers for Envelope3/4, original post-effects Patch Volume,
  and the remaining voice/effect/control graph. The present Patch Volume gain
  table is a calibration, not the recovered original post-effects law.
- Complete native-resource admission for the remaining processors. Engine now
  rejects an authored native amplitude/filter envelope when its resource is
  absent, preserving the current patch. MPC keeps missing-resource playback
  silent. MPC adapter audio validation now requires the envelope resource in
  its disposable fixture; a no-resource fixture cannot qualify native audio.
- Validate live edits, reset, copy/move, old/new state recall, both wrappers and
  endpoint travel. Original-instruction and audible comparisons are separate
  from storage and unit-conversion tests.

The broader renderer limitations remain recorded in
[fallback removal](ti2-no-fallback-removal.md) and the
[recovery campaign](ti2-completion-100/README.md). Keep their admission/resource
guards in place while implementing the missing integrations. No complete native
mapping or TI2 sonic-parity claim follows from this checkpoint.

## Validation of this checkpoint

- Native parameter tests exercise all128 values of the ten envelope coordinates
  and eight desktop ADSR controls, original-byte preservation, legacy migration,
  invalid-input rejection and allocation-free original parameter projection.
- Envelope engine checks pass for live edits, slope/ramp state, release,
  allocation, both native rates and missing-resource rejection.
- The native regression gate was completed in stages: the completion components
  and preceding C++ tests passed; importer assertions were updated to account
  for distinct retained original bytes, then importer and CLI/extraction checks
  passed. Legacy calibration fixtures select their portable mode explicitly;
  native fixtures provide envelope resources. No acceptance threshold changed.
- The full MPC adapter, performance-matrix adapter, controller lifecycle adapter
  and legacy parameter-order checks pass. Endpoint and state tests verify that
  the ordinary control, retained raw alias and original parameter byte agree.
  Original5927 indices and existing native alias assignments remain unchanged.
- All33 native skin checks pass. Only generated envelope value suffixes change;
  Q-Link routes and navigation remain unchanged.

These checks do not include an installed MPC, a rebuilt VST3 bundle, or a new
original-firmware audio equivalence cohort. Private validation receipts retain
resource hashes, failures and scratch cleanup results without publishing the
resource data.
