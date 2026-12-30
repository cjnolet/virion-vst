# Transient plot display parameters

The user now permits parameters as the transport for waveform and wavetable
visuals, provided the display outputs are nonautomatable and are not assigned
to Q-Links. The earlier proposal to replace this transport is superseded; no
new host drawing interface is required for the approved design.

Plots must continue to follow relevant shape, pulse-width, table-selection and
position controls accurately. Projects and portable presets store those
musical controls, not the generated plot samples. A project load rebuilds the
visuals from restored controls and available resources.

## Implementation

- Keep the existing accurate native plot renderer and parameter bindings.
- All 3,773 `visual.*` fields in the current schema remain read-only and
  nonautomatable. This namespace includes legacy carriers and other derived
  display/status outputs, not 3,773 active waveform samples.
- Schema generation rejects visual outputs made editable, marked as UI controls
  or bound to musical Patch expressions.
- Navigation generation rejects visual Q-Link destinations. Compact-host
  projection checks the destinations after resolving native aliases, so a low
  reused slot is classified by its real canonical control.
- All 178 current generated Program/Screen Q-Link assignments avoid visual
  outputs. Tests also check dynamic shared-knob destinations and both compact
  parameter ordering profiles.
- Virion filters `visual.*` records from project and portable preset chunks and
  ignores them in old chunks. Canonical controls, pending canonical UI edits
  and project-only settings retain their existing meaning. The restore epoch
  rebuilds coherent plot frames; historical parameter IDs are not reindexed.

These guarantees apply to Virion's supplied mappings and API automation flags;
they are not a claim that the plugin controls every host's custom mapping UI.

## Validation and remaining limits

[Policy checks](../validation/visual-parameter-policy.json) cover actual
`effCanBeAutomated` responses for all visual outputs, static/dynamic Q-Link
routes, new and legacy project state, generation rejection cases, and both
compact profiles. Nine catalogue checks and 31 native skin checks pass.
No schema, TUI, sound resource or audio processing change was needed to retain
the approved plot transport.

The preceding [state validation](../validation/transient-plot-state.json)
passed the full O0 adapter suite, including all 256 factory programs, and the O2
focused state/live-plot checks with actual resources. The native O2 library
compiled, but the unmodified full-view SDK host test failed with 61 state
readback mismatches (17 checks passed, 511 warnings and six failure messages).
It expects every exposed readback to return after restoration, including
transient plot values. Only five individual mismatches were printed: Resource
Status and four `visual.segment.*` outputs. The remaining mismatches have not
been individually classified; do not claim all are display-only. This failure
is retained and has not been waived or presented as a passing release gate.

The removed parameter-free constraint is no longer a dependency. Full native
host/release qualification is still open. No push, install or device test was
performed. All owned disposable builds, copied resources and test workspaces
were removed; original resources and release packages were preserved.
