# Usage and resources

Start with the repository's `README.md` and the guide for the requested target.
Use `docs/engine.md` and `docs/virus-sysex.md` for engine and import details.

## Desktop VST3

Use `desktop/README.md` for macOS installation, DAW controls, and troubleshooting.
Virion is a stereo instrument with one patch per instance. Load it on an
instrument track and use the DAW's generic editor and automation. The standard
bundle has six native presets. Use **Init** to test MIDI and audio routing
before diagnosing a silent imported preset.

For the full EDM library, use the compatible local TI2 resources listed in
the desktop guide and place both bank files under `Presets/` inside the
content folder. The desktop wrapper can use bundled Content or read a local
folder from the DAW process's `VIRION_VST3_CONTENT_DIR` environment variable.
Quit and relaunch the DAW after changing the folder or files. Keep the
resource set available when reopening projects that use those sounds.

## Native listening and presets

From the Virion repository root, these entrypoints are defined by the Makefile and CLI tools:

```sh
make all test demo
./build/preset-tool save motion build/my-patch.virion
./build/render-demo build/my-patch.wav build/my-patch.virion
./build/preset-tool list-virus /path/to/bank.syx
./build/preset-tool report-virus /path/to/bank.mid 0
./build/render-demo build/imported.wav /path/to/bank.mid 0
./build/preset-tool extract-virus /path/to/bank.mid 0 build/original.syx
```

Choose fresh output paths when preserving previous results. The final index selects the bank entry. Lossless retained-source export does not mean full TI playback compatibility. Native `.virion` preset files do not retain the original host tempo; use the source tempo explicitly for a converted preset experiment.

## MPC usage

The installable unit is the entire generated `FreqHeads - VST - Virion` folder, placed inside `VST2 Plugins` at a chosen drive's root. Keep the full folder and Content together. Derive the release filename/version from the current package manifest/output instead of copying an old version number. Check current OS/model support in the SDK and Virion documentation; Virion is an instrument and is not supported by the effects-only MPC Sample.

The plugin appears under External Plugins after the MPC rescans. Preserve the project before removing/re-adding an instance or restarting. The adaptive FX UI groups editors into two states; its layout does not define DSP effect order. Expanded FX and experimental recovered adapters are opt-in; visible algorithm labels are not proof of recovered TI algorithms or additional factory preset banks.

Personal `.virion`, `.syx`, `.sysex`, `.mid` and `.midi` files are loaded from
`Virion/Patches/` at the root of mounted MPC drives, including subfolders.
Save the project and reopen the instance after adding files. Exported MPC
category presets may embed installation paths. Verify the target path and
regenerate the export for the intended drive when needed.

## Resource diagnosis

Inspect `scripts/build_mpc.py`, current Content and loader diagnostics. Original-resource oscillator tables and waves are a dependency pair; a valid-looking single file is insufficient. Current build flags map to these Content names:

| Build flag | Destination under Content |
| --- | --- |
| `--ti2-oscillators` | `ti2-oscillators.tables` |
| `--ti2-waves` | `ti2-waves.t2w` |
| `--ti2-envelopes` | `ti2-envelope.tables` |
| `--ti2-filters` | `ti2-filter.tables` |
| `--ti2-arp` | `ti2-arpeggiator.patterns` |

Other loaders may use `ti-wavetables.vwt`, `classic-waveforms.vcw` or local effect profiles. Read the current code for supported resource versions and fallback/error behavior. Resource files are external dependencies, not embedded in a saved project; keep their hashes with reproducible sessions. Missing-resource diagnostics should remain explicit; do not silently substitute a different model to make a preset audible.

The recovered oscillator backend runs at48kHz. The MPC adapter handles host-rate conversion and reports latency; standalone renderer latency, MPC SRC latency and firmware API latency are different. Use the current implementation/tests for supported rates and reported latency. Desktop host checks do not demonstrate real MPC touch, project lifecycle, CPU or audio performance.
