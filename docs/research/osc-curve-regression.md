# Recent oscillator display regressions

The user reports artifacts in Classic and HyperSaw displays, reduced clarity
in 3D wavetable views, and progressively slower OSC openings. MAIN remains
consistently fast. The waveforms reportedly looked correct before recent
changes; coarse sampling alone is not an established explanation for that
regression.

An installed diagnostic gave the four native timing constants distinct model
names and separated the clipped release endpoint from sustain. It did not fix
the slowdown. Do not promote it as a correction. Earlier absolute-bounds-only
and direct-binding-only experiments also did not establish a fix.

In the examined skin, MAIN expands to 441 native widgets, including 266
Envelope, three Path and 11 Focus leaves. OSC expands to 586 widgets,
including 216 Envelope, three Path and 71 Focus leaves. Both pages' 96
Classic/HyperSaw cells bind the same four-sample groups; their heights differ
(240 and 204 pixels). These are static description counts, not measurements
of native allocations, listeners, retention or loading time. They do not
establish a specific native lifecycle defect.

## Earlier curve construction comparison

Commit `44a80f285901d8d632e20e9fc1e350ae2542842a` replaced individual curve
definitions containing direct sample handles and explicit child pixel bounds
with shared style definitions, placement aliases and relative child bounds.
Its parent `f909aa7dba0588f161bfd2e553332d239eb9c2da` identifies the earlier
construction. This is an investigation boundary, not a confirmed culprit.

`mpc-skin/scripts/prepare_osc_curve_comparison.py` is an opt-in staging tool.
It reads an exported plugin archive and writes only a fresh `TUI.json` and
receipt. It restores direct curve handles and explicit bounds only for
oscillator plots on MAIN and OSC, retaining current layouts, visibility gates,
controls, Q-Links, parameter mappings, samples, styles and other tabs. Dense
3D Path reference geometry and replacement lists are preserved. Nothing is
installed, restarted or changed in the production generator.

```sh
python mpc-skin/scripts/prepare_osc_curve_comparison.py \
  --sdk /path/to/mpc-plugin-builder-sdk \
  --archive '/path/to/export/FreqHeads - VST - Virion 0.1.29.zip' \
  --out /path/to/fresh-comparison \
  --host-parameters 4009
python mpc-skin/tests/osc_curve_comparison_test.py \
  --sdk /path/to/mpc-plugin-builder-sdk
```

Use the actual exported host parameter count. Validation uses that archive's
Q-Links and image assets in an automatically removed temporary directory.
The ordered JSON roundtrip preserves duplicate keys. An inverse proof checks
that restoring only changed oscillator roots and dropping appended definitions
recovers every original field. Focused tests exercise direct samples, clipping,
untouched filter definitions, dense paths, mode gates and rejection of unknown
geometry. Neither a compiler nor the host simulator instantiates MPC widgets;
they cannot establish this comparison's hardware appearance or loading slope.

The prepared full-skin comparison passes SDK validation with zero errors and
warnings for the examined 4,009-slot package. **Hardware validation is pending.**
This tool does not establish a fix for waveform artifacts, 3D clarity, or the
OSC opening delay. Do not enable the older construction by default on this
evidence. Installation and a saved-project restart require explicit user
authorization. Before any comparison, export and identify the current installed
package, preserve exact rollback, change only its TUI, and verify all installed
file hashes. Compare the same preset across repeated MAIN/OSC visits, checking
both waveform continuity and 3D appearance. Keep failed outcomes in the record.
