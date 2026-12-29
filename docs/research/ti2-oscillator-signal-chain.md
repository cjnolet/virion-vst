# TI2 oscillator signal chain

The controls below were checked with the local TI2 firmware in the calibrated
OsTIrus reference. The isolated renders required all 512 program bytes to
match the intended settings, two DSP memory mappings, and zero emulator
faults. Instrumented cases also matched the untouched reference audio
byte for byte. The firmware, private resources, and reference audio are
local research inputs. Virion renders with native code.

| Control | Implemented signal path |
| --- | --- |
| Oscillator Balance, Sub Level, Noise Level | TI matrix destinations add signed raw steps before the existing control curves. |
| Oscillator Volume | The ordinary recovered mixer applies destination 22 before the A36 section curve. At full source output, the observed Pressure route contributes two raw A36 steps per signed depth unit and the LFO 2 and Arp Input routes contribute one. A positive route can open a section saved at zero. The independent noise bus keeps its own gain. |
| A27 and A162 | Classic FM, HyperSaw Cross-Sync, and Wavetable FM share the saved amount. Wavetable uses frequency modulation for raw A162 zero and phase modulation for values 1–6. A Classic mode value above one survives a model switch. |
| A28 Sync | Classic OSC2 receives hard sync. With OSC1 HyperSaw and Sync active, OSC1 uses A27, Filter Envelope, and Velocity for Cross-Sync. OSC2 also uses these controls when it is HyperSaw. Classic and Wavetable FM yield their shared controls to OSC1 HyperSaw in that case. |
| Phase Init | A nonzero A163 starts OSC2 and OSC3 at opposite phase offsets. OSC1 holds the fixed phase origin. |
| OSC3 Slave | A separate Classic oscillator follows OSC2's effective Shape, spectral selector, pitch and width. Its dry output follows the OSC2 balance and remains outside the ring input. |

The A27/A162 behavior was checked across six live model transitions, before
note-on, with independent amount-zero controls. The original HyperSaw
receiver adds the direct sync and envelope-depth matrix offsets before
decoding the common controls. The effective sync base also sets the lower
limit. Fixed LFO2 → FM uses its own signed taper on this path. Controlled
firmware captures cover signed amounts, fractional input, both range
limits, simultaneous envelope and velocity, and positive and null
conditions for OSC1 and OSC2.

Separate original captures confirmed audible Filter Envelope and Velocity FM
depths (A30 and A178) in all six OSC2 wavetable-family modes with A27 active.
Both Soft Knob assignments now reach the applicable native wavetable or
HyperSaw receiver. The exact depth taper and FM arithmetic in the table
modes remain open.

## Sub, noise, and split routing

The Classic sub follows OSC1 down an octave. With an advanced OSC2, the
Classic sub fades with OSC1 as Oscillator Balance moves toward OSC2.
A Wavetable-family OSC1 omits the Classic sub. Each HyperSaw oscillator
blends with its own embedded HyperSub, and the Sub Shape control applies
to the Classic branch. The MPC Sub Shape and its Q-Link are available
whenever OSC1 is Classic.

The reference checks included 293 isolated audio cases and 1,536 exact
Classic Sub setter words. Square and Triangle differ in the separately
mixed Classic sub, and the HyperSub branch is shape-independent. Split
sends the Classic or embedded OSC1 sub through Filter 1 and OSC2 HyperSub
with its oscillator through Filter 2. Noise remains on Filter 2 in
Split and in the shared source mix in Serial or Parallel. Noise Color
also affects the noise used as a Classic FM source when audible Noise
Level is zero.

An assignable-LFO follow-up checked both LFOs with signed depth ±12 and
Noise Level at raw 0 and 64. Their sustained square plateaus track a
single raw Noise Level step per depth unit. The positive plateau at raw
0 differed from static raw 12 by less than 0.000001 RMS, while static raw
24 differed by about 0.00187 RMS. Negative depth at raw 0 stayed an exact
null. A follow-up verified that matrix LFO 2 uses the same one-step scale.
At maximum positive depth, assignable LFO 1 and matrix LFO 2 expand the
stored +63 to full-scale +64. Clocked and shaped LFO trajectories remain
outside this plateau check.

## Slave and phase

The original Slave dispatch loads OSC2-side controls and enters a separate
Classic renderer. In paired Off/Slave captures, its residual followed the
Classic Shape and spectral waveform across all eight primary modes. The
observed OSC3 mixer ingress followed the original OSC2 balance curve.
Slave left OSC1-only, Split Filter 1, and qualified ring-only controls
unchanged. Local OSC3 Volume, Semitone, and Detune had no effect in Slave.

Firmware stores opposite fixed phase words in OSC2 and OSC3. Their
relative offset is `(64 − A163)/64` cycles for nonzero A163, modulo one
cycle. The separate native oscillator can therefore cancel OSC2 at the
half-cycle setting. Native checks exercise this, table/Classic waveform
independence, retained local settings, the Split bus, held modulation,
callback partitions, and allocation-free rendering.

The remaining differences include the original free-running and muted
Slave phase history, its separate Fine detune calculation, and an
unresolved advanced spectral-selector value of 64. Virion uses spectral 0
for that edge. The 19 factory Slave programs all use selectors 0–63.
Noise Color still uses an approximate filter response. Classic hard-sync
discontinuity shaping, Classic FM depth, Punch, and the dynamic filter
saturation coefficients reached by A36 remain approximate. The MPC Slave
preview still uses OSC2's visualization. The original source and modulation
clocks remain partially reconstructed.

## EDM bank and remaining differences

The same 256 factory programs and frozen reference renders were compared
at 48 kHz, 256-frame blocks, and 288,000 frames per program. The comparison
used zero offset and no gain fitting or normalization. Against `f7ae462`,
135 native renders were byte-identical, 46 moved closer to the original
reference on full-render spectral RMSE, and 75 moved farther away. The
median spectral RMSE rose from 9.62 to 10.16 dB. Near-full-scale sample
counts rose from 16,591 to 19,064, spread across 31 programs instead of 32.
There were no newly affected programs.

- The Matrix improved from 9.51 to 7.21 dB. The original program's Sub
  Level change is an exact null, as expected for its OSC1 model. The
  intermediate double-scale LFO 2 route reached 30.85 dB. The measured
  A36 producer scale removes that regression.
- In counterfactuals, restoring the old Noise Level scale reproduced the
  DarksideKS baseline and nearly reproduced SimmFill's baseline error.
  The same substitution worsened Heave HS. Original assignable and matrix
  tests support the corrected scale. Differences in the clocked LFOs or
  later stages of those programs remain open.
- Restoring the separate Sub in Freaks KS reproduced the baseline
  spectral score and its higher near-full-scale sample count. Original
  isolated tests show that this OSC1 model omits the separate Sub.
  Console KS is closer as a whole patch with the old OSC3 copy. Firmware
  confirms a separate Classic oscillator, whose rendered pitch, gain and
  phase history remain open.

The native and comparison suites, focused sanitizer test, resource-backed
MPC adapter checks, and 31 native skin tests cover this source change.
The full preset bank still has fidelity regressions. Physical MPC
verification remains open.
