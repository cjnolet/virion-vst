# Native source/matrix integration into main

This integrates the frozen native recovery snapshot in `854ea1c` with public
main `066075e`, preserving the desktop VST3 wrapper and MPC browser, category,
Soft Knob and distortion-quality changes. The production signal path remains
native. Firmware and the instruction reference are research dependencies only.

All 5,924 published MPC parameter IDs retain their numeric indices. The three
new fields (`ti2ControlSmoothMode`, `ti2PatchVolumeControls` and
`ti2PatchVolumeRaw`) append to the schema, for 5,927 parameters and 534 native
bindings. They use the existing hidden storage mechanism, preserving scarce MPC
skin aliases and saving imported metadata without exposing redundant controls.

The [source/matrix report](ti2-source-matrix-binding.md) describes the recovered
endpoint and its original-instruction checks. That report's hashes describe its
frozen pre-integration snapshot. The integration receipt records the combined
source and wrapper checks separately.

The SDK host simulator was also exercised with a fixture containing the two
tracked preset banks but no extracted TI2 resources. Its all-parameter state
comparison fails on browser/visual readouts on both unmodified main and the
merged code (86 and 63 reported mismatches respectively). Both runs report
silence with this resource-incomplete fixture. These are failed diagnostic runs,
not a passing MPC audible-playback or host-state qualification. Dedicated
adapter state tests are the separate gate for the intended state contracts.

Complete ordinary MIDI-to-output TI2 reconstruction, remaining engine-wide
fallback removal, full-preset sound parity and physical MPC qualification remain
unfinished. This integration does not change those claims or install a plugin.

The combined full native suite, four SDK adapter suites and four additional
MPC browser/state modes pass. The macOS arm64/x86_64 desktop build, Steinberg
CTest validator, and actual desktop MIDI/automation/state host checks pass.
All used the pinned DSP Lab headers; desktop hosting also imports the pinned
installed package, with existing host dependencies from the shared environment.
Temporary builds, fixtures and renders have been removed. Scalar results and
source/log hashes are in the [integration receipt](../validation/ti2-source-matrix-main-integration.json).
