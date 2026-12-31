# Virion Desktop VST3

Virion is a stereo software instrument for VST3-compatible DAWs. Each instance
plays one patch. For Akai hardware, see [Virion for MPC Standalone](../mpc/Virion/README.md).

[See the desktop parameter reference and patch workflows](../docs/user-guide.md#desktop-vst3-parameter-reference).

## Install and play

Start with a `Virion.vst3` bundle. For compilation instructions, see
[Build from source](#build-from-source).

1. On macOS, copy the full `Virion.vst3` bundle to
   `~/Library/Audio/Plug-Ins/VST3/`. Use a build for your Mac or the universal
   build for Apple silicon and Intel.
2. Rescan VST3 plugins in your DAW, add **Virion** to an instrument track, and
   play a MIDI note.
3. Choose a sound with **Preset** in the DAW's generic plugin editor. The
   standard bundle includes Init, Pluck, Pad, Bass, Brass, and Motion.

Use your DAW's plugin editor or automation lanes to edit sounds. Virion
responds to velocity, sustain, pitch bend, mod wheel, and channel pressure.
The arpeggiator and tempo-synced effects follow your DAW's tempo.
Save sounds with your DAW's preset commands. Your project recalls the patch
and its settings when you reopen it.

## Optional TI2 resources and EDM presets

The six built-in sounds are ready to play without extra files. The EDM banks
appear in **Preset** when Virion has the matching TI2 resources. For a bundle
with those resources included, open Virion and choose an EDM preset.

To use a separate content folder, place the
[matching TI2 resources](../mpc/Virion/README.md#optional-local-resources) in
that folder. Use version 9 oscillator tables, version 4 envelope tables,
version 8 filter tables, and version 3 effect tables. Include
`ti2-equalizer.bin` v1 for authored EQ, `ti2-phaser.bin` v2 for wet Phaser,
and the complete 22,773-byte `ti2-character.bin` for all nine native Character
profiles. The earlier 21,634-byte profile bundle supports selectors1,2,4,5,6,7,8;
native Vintage3 requires the authenticated empty graph in the complete bundle. The standalone
`ti2-analog-boost-word.bin` supports Analog Boost only. The old
`ti2-analog-boost.bin` grid cannot satisfy native Analog Boost admission.
Place the [two EDM banks](../presets/README.md) in its
`Presets/` subfolder.

Quit your DAW and launch it again from Terminal. Substitute your DAW's name
and the full path to the content folder.

```sh
open -a "Your DAW" --env "VIRION_VST3_CONTENT_DIR=/path/to/Content"
```

Use the same content folder when reopening a project that uses EDM presets.

## Troubleshooting

- **Virion does not appear.** Check that the full `Virion.vst3` bundle is in
  your VST3 folder, then rescan plugins.
- **Virion is silent.** Choose **Init** to check MIDI routing and track volume.
  If **Init** plays and an EDM patch is silent, restore its TI2 resources and
  restart the DAW.
- **The EDM banks are missing.** Check the names of both MIDI files and make
  sure the complete resource set is available. Restart the DAW after replacing
  files or changing the content folder.

## Build from source

See [Build Desktop VST3](../docs/build.md#desktop-vst3).

Character effects use the private `Content/ti2-character.bin` resource. Select
Vintage 1/2/3, Pad Opener, Lead/Bass Enhancer, Stereo Widener or Speaker Cabinet
in the Character Type menu. Widener and Cabinet expose Amount and Tune. Cabinet
has one original model; there is no separate cabinet-type or microphone selector.
Fixed profiles ignore Amount/Tune, and the original Vintage 3 template is empty.
See [native Character playback](../docs/research/ti2-character-playback.md) for
resource generation, packaging, verification and fidelity limits.
