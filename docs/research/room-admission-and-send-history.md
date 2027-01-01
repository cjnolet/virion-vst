# Expanded Room admission and Send history

This is a local candidate investigation on `2d37b570`, following the
Classic Chorus, Phaser, common high-pass and Cabinet placement corrections.
It is not a complete TI2 parity or release qualification.

The Expanded effects chain previously bypassed the existing recovered Room
consumer. The candidate calls it at the reverb slot after Delay and before
Cabinet. Its existing imported/nonresearch, 48 kHz, resource, Send-curve,
Reverb-mode, matrix-offset and supported-time guards remain in force.
Unsupported configurations retain the portable reverb. An active Room keeps
its tail when Mix reaches zero; explicit bypass clears it. No output boost,
normalization, limiter, preset exception or new parameter is introduced.

## Static preset results

The fixed twelve-preset comparison completes 24 native captures, with all
twelve baseline captures first and all six declared unaffected controls
exact. Original level context comes from the retained calibrated stock
captures; there is no new original capture, alignment or fitted gain in this
comparison. All four regional outcomes, including regressions, are in
[the 96-row report](../validation/room-admission-regions96.csv).

| Preset and region | Previous level gap | Room candidate gap |
| --- | ---: | ---: |
| PlukSwl1BC, held | −25.617 dB | −1.625 dB |
| PlukSwl1BC, tail | −37.829 dB | −2.726 dB |
| PlukSwl2BC, held | −18.035 dB | +1.438 dB |
| PlukSwl2BC, tail | −42.044 dB | +0.043 dB |
| VerbPad BC, full | −16.538 dB | +4.652 dB |

VerbPad's held excess is +8.203 dB, and ES Emotion's is +12.823 dB.
CXS SQ2 near-rail samples increase from 391 to 1,025. These remain unresolved
causal regressions. Restoring PlukSwl's missing tail does not establish that
the complete Room chain is accurate. A near-rail count alone also does not
identify the faulty stage.

## Separate Send-history correction

Expanded Room also read a static Mix target instead of advancing the ordinary
Send smoother. The correction advances that carrier exactly once per sample,
including disabled, resource-missing and matrix-fallback intervals. With
Classic Chorus absent, matrix updates refresh only the newly shared Send
target; unrelated legacy carriers retain their prior policy. Size, damping,
color and time keep the ordinary Room's direct configuration path.

`tests/imported_room_send_test.cpp` uses authored antiphase input and synthetic
resources to isolate the dry Send contribution. It covers all four Rooms
with and without Classic Chorus, manual Mix changes, bypass, resource loss,
predelay fallback and actual Send-destination modulation. The old source
fails at frame 512. Removing only the matrix-target refresh fails at frame
5,376. The complete correction passes all eight profiles under optimized
and address/undefined-behavior sanitized builds.

Twelve additional candidate-only stock captures reproduce every preceding
Room-candidate WAV, float stream and regional scalar exactly. Those fresh
static loads do not exercise the edit defect: this result preserves the
static regressions above and makes no claim to resolve them.

## Remaining causal work

Retained original traces contain 3,068 working-control observations each for
VerbPad and CXS SQ2, with constant Send/time/decay/damping/color. A subsequent
read-only extension at the same verified pre-builder site records the live
nine-word external bank. Its seven calls comprise two calibration captures,
two untouched stock controls, two observed stock captures and an observed
VerbPad repeat. All previous audio goldens, both stock program readbacks,
fault/MMU checks and restored observation sites pass.

Across 9,204 observed records, seed indices 1/4/7/8 match the native resource
without a mismatch. This rejects that proposed seed discrepancy for these two
stock programs. It does not prove every writer or transfer in the complete
algorithm. The five rebuilt entries are zero at the first observed pre-builder
visit and configured afterward; these are pre-builder global observations,
not current-owner post-builder snapshots or proof of the first activation.
There is no justification here for changing the seed values or fitting gain.

The [combined 300-preset replay](joint-r1-preset-parity.md) preserves the
remaining regressions. Only two of its seven newly railing presets enter the
Room helper; the other five require a separate Chorus/connected-stage
investigation. Original caller activation, phase and history remain open
questions, separately from the verified fixed-state Room components.
The [combined Patch Volume consumer gap](patch-volume-consumer-gap.md) is
independently confirmed for VerbPad, but its measured intervention explains
only part of the remaining level error.

Temporary audio, physical observations and disposable executables from the
24- and 12-capture studies have been removed. Small receipts, source recipes,
hashes and scalar results remain. No device installation, hardware CPU or
listening acceptance follows from these tests.
