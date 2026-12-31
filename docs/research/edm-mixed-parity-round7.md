# EDM and user preset parity, round 7 checkpoint

This checkpoint preserves the Classic rhythm-delay candidates and the clipping
investigations from the 512-preset comparison. The candidates live in
`docs/research/edm-mixed-parity-round7/` as independently applicable patches.
The build and plugin runtime continue to use the production DSP.

## Cohort and protocol

The frozen baseline uses Virion revision `30094faf519bb71837c113f5f3482a16269300eb`
and DSP Lab revision `22502a639b0f92634b7be846572f1e33f7096d29`. The bank contains
all 256 EDM presets and 256 distinct user presets selected with seed
`2026123107` from the device's `Virion/Patches` directory. The eligible user
pool had 2,583 unique payloads after filtering and deduplication. Empty
placeholders and presets requiring external input were excluded.

Each patch uses the same synthetic MIDI 48/55/60 chord, 48 kHz, 256-frame
blocks and a fresh renderer. Comparisons use raw stereo output at zero offset
with no fitted gain, delay, pitch or phase. All 512 baseline renders met the
reference requirements, including full 512-value program readback, both DSP
memory mappings and zero emulator faults. The separate investigator reviews
are still in progress.

Baseline median held spectral error is 7.473 dB and median absolute held
level error is 2.148 dB. Virion has 216,259 near-rail samples across the cohort
and OsTIrus has 43,845. All eligible presets rendered audio in Virion.

## Classic rhythm delay

On the user program in comparison slot 72, the isolated mode 21 pluck gives
the first stereo echoes approximately 30,000 samples on the left and 24,000
on the right at 120 BPM. Frozen Virion returns both near 22,272 samples.
The original left tap moves to about 24,000 samples at 150 BPM and folds to
about 20,000 samples at 90 BPM. Modes 6, 15, 17 and 18 independently confirm
the stereo ratio behavior. Raising Delay Depth to 20 advances the original
mode 21 left repeat about 896 samples. Native output is byte-identical
across that Depth sweep. Send zero gives an exact Depth null in both engines.

The Send-only correction moves the slot 72 held spectral error from 35.038
to 26.659 dB and the release-level error from −13.195 to −8.119 dB. The
routed candidate restores a measurable Depth response with Reverb bypassed,
and matches the original's exact nulls when the assigned Time or Rate depth
is neutralized under that condition. In the authored routed comparison, held
spectral error falls to 18.321 dB and the release deficit to 5.663 dB. The
full-patch Time and Rate contrast still implicates a shared Reverb receiver.

The full triangle-motion replay changed 53 of 512 native outputs. The other
459 were byte-identical. All 53 changed cases reproduced the original
reference audio and passed readback again. Held spectral error improved on
43 and worsened on 10. Release level error improved on 30 and worsened on 23.
Eight presets gained near-rail samples. In the changed subset, the count
rose from 380 to 13,321. Opener3 BB accounts for 12,108 of the added samples.

The isolated mode 21 Send sweep shows a wet return through raw Send 121.
At raw 122–127 only a quiet dry pulse was detected with the tested short
gate. The cause and wider scope of that boundary remain open. The prototypes
used a provisional Send bound of 124 and retain that setting in their patches.

## Clipping investigation

- Pacific KS already reaches the rails with Delay bypassed. Flattening its
  EQ clears the crossings. The motion prototype reproduces the stock peaks
  and crossing counts through Delay input. The recovered Send exposes the
  upstream problem at the final output.
- Opener3 BB has the same measured input peaks and full-scale counts through
  Delay input in both native arms. Its Delay output peak rises from 1.1685
  to 2.1687 with the motion prototype. In the static comparison, neutralizing
  the Mid EQ band clears the clipping in both engines. Isolated EQ gains
  agree within 0.002 dB at seven note frequencies on both Opener3 and Pacific.
  This isolates an interaction between processing stages without identifying a
  faulty static EQ curve.
- Applying the original signed 24-bit bounds at the delay send, filtered
  reads and feedback stores reduces the Opener3 regression from 12,108 to
  11,843 added near-rail samples. The seven other regressions retain their
  counts. The bound experiment preserves the primary delay and upstream
  candidates for continued investigation.
- PressureKS yields 12,407 original and 23,409 native near-rail samples at
  the authored Rectifier Drive 66. Drive 32 reduces the original to 10,814
  and raises the native count to 36,113. With the Rectifier off, both
  engines are invariant across those Drive settings. Flat EQ nearly or fully
  clears the crossings. Phaser bypass still leaves substantial native excess.

## Reproduction and current main

Apply one patch to a separate checkout of the frozen baseline with
`git apply --check <patch>` followed by `git apply <patch>`. Each patch is a
complete variant against that baseline. Use the exact runtime dependency and
local reference resources described in the comparison guide. The candidates
pass the existing routed-delay and rhythm-delay stability checks.

The routed patch also applies to public main
`4890a806b7c6aec4fa4fe7234e059446585a6ea9`. With that revision's DSP Lab
runtime pin `6250403bde67f4715bdb65bd2812be23cd615b2d`, all ten baseline
and all ten routed native renders reproduce the corresponding frozen hashes.
The comparison applies to these 48 kHz renders. A release build and hardware
qualification remain open.

- [Send-only patch](edm-mixed-parity-round7/classic-rhythm-send.patch)
- [Static tap patch](edm-mixed-parity-round7/classic-rhythm-static.patch)
- [Triangle motion patch](edm-mixed-parity-round7/classic-rhythm-motion.patch)
- [Routed motion patch](edm-mixed-parity-round7/classic-rhythm-routed.patch)
- [Signed-word storage ablation](edm-mixed-parity-round7/classic-rhythm-word-stores.patch)
- [Scalar evidence and provenance](edm-mixed-parity-round7/evidence.json)
