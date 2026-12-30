# R7: original room recovery and the remaining level cascades

This is a local research/integration result, not a qualified MPC release. The
current candidate needs the explicitly selected private V3 effect resources;
existing V1 resources retain the previous reverb. No plugin was installed,
application restarted, commit created or branch pushed during this continuation.

## Correction and original-instruction evidence

The previous four-comb/two-allpass fallback is not the TI2 room graph. The new
`ti2_room_reverb.hpp` composes its half-rate input, shared external-memory room,
Color filter, predelay and full-rate interpolated return. Original geometry,
coefficient seeds and curves remain private resource inputs. V3 additionally
uses authenticated local clock inputs recovered from the original tempo
producer and live two-DSP snapshots. No extracted tables are embedded in code.

The original X/Y external ring aliases; two independent arrays are insufficient
for this composition. Validation therefore includes the actual shared aperture,
complete ring state and retained head positions, not just initial output words.
A sample-streaming equivalence test also verifies that the composition does not
introduce an extra block of audio latency.

The fixed-width room core, all 65,536 Decay/Damping setter pairs, and 1,152 Color
words match original instruction execution. Longer stream tests compare
67,362,816 words at zero Time, and 202,088,448 at fractional/intermediate/maximum
Time, including the input writes and shared ring. Complete Send/dry/downsample/
input/room/reconstruction tests match 1,048,576 audio words. A separate complete
1,048,576-word test covers retained predelay smoothing/ramp histories during
Time edits. These are component claims; they do not establish complete source,
voice, FX-chain or physical TI2 equivalence.

Native tests additionally cover reset, odd-frame deep copies, independent
instance edits, finite tails, zero process allocations and ASan/UBSan. Send Mix
zero now preserves an already-running original room tail; explicit module
bypass resets it. The ordinary effects regression still passes.

Admission is deliberately explicit: imported TI processing, 48 kHz, Reverb
mode 1 and appropriate private resources. Unsupported feedback modes, other
rates, unqualified modulation and noninteger/out-of-range synchronized host
tempos keep their existing paths. The stored-tempo clock cohort is 63–190 BPM.
No parameter IDs, Patch fields, QLinks or state serialization were added for
the room's derived coefficients or ring histories.

## Same-source 300-preset screen

All 256 EDM and 44 eligible user occurrences completed with no invalid or
missing rows. Relative to the current-main V1-resource baseline with the
independently proven neutral-fold correction, V3 changes 89 outputs. Total
clipped samples fall from **67,241 to 64,774**. The final lifecycle-corrected
source reproduces all 300 first-screen PCM hashes exactly. A subsequent invalid-
resource span guard and comment cleanup preserve all five problem-preset
outputs exactly and pass native/sanitizer tests; no additional full300 run is
claimed for that guard-only edit.

Selected full-patch held-window measurements, in dBFS:

| Preset | Previous native | Corrected native | Original |
| --- | ---: | ---: | ---: |
| VerbPad BC | -65.977 | -34.577 | -35.724 |
| ES Emotion | -65.175 | -35.093 | -35.251 |
| PlukSwl1BC | -60.028 | -34.442 | -34.172 |
| PlukSwl2BC | -53.056 | -31.753 | -30.994 |
| DreamnPdBB | -44.397 | -35.198 | -33.731 |

The fresh singleton reverb controls reduce VerbPad's previously measured large
wet deficit to 0.393 dB, and SkyObserve's to 0.358 dB. Stock complete SkyObserve
still has a 13.599 dB deficit; stock BloopChat still has a 17.375 dB deficit.
Do not transfer the singleton result to their stock Unison/FX chains.

The bank replay compares fresh native output with retained original scalar
levels/rails. Fresh original/native full-patch and controlled-intervention
renders were also run for the named problem presets, but this is not a new
300-preset full-buffer spectral match. Earlier R4/R5/R6 totals belong to their
own sources/resources and cannot substitute for this current-main comparison.

## Cascading failures retained and investigated

Two presets acquire 202 additional clipped samples in the V3 bank comparison:
SEAPAD3 FZ gains 127 (14 → 141), and SEBTRANCXM gains 75 (232 → 307). These are
not waived. Fresh original controls retain stock Unison and independently
neutralize the upstream FX and EQ:

- SEAPAD3 FZ already has 31 native rails with Reverb off versus zero original.
  Its room-only path with authored EQ has 141 versus zero; flattening EQ removes
  all those rails. The corrected room exposes an upstream EQ/gain/word-domain
  dependency. The authored EQ boost must remain enabled while that dependency
  is investigated.
- SEBTRANCXM has 52 native rails even in the dry, flat-EQ control versus zero
  original; its room-only flat-EQ arm has 486 versus zero. This is not solely an
  EQ-admission defect. Source/voice-sum and effect/output numerical domains
  still need separation.
- BloopChat's dry, flat-EQ arm is only 0.580 dB louder in RMS but still has 162
  rails versus zero. Its flat-EQ room-only path remains 10.552 dB too quiet.
  The exact room component does not establish a correct complete source/FX bus
  bridge or source spectrum.
- SkyObserve is already 12.075 dB too quiet with Reverb off and its other
  authored FX retained. Correcting the room does not repair that upstream
  chain. Its flat-EQ dry control has a smaller 3.749 dB deficit.

The earlier matrix named `all-fx-off` retained the authored EQ. Its original
recipe and results are preserved; it must not be described as an EQ bypass.
The new explicit flat-EQ arms are separate controls, not rewritten history.

The neutral zero-Drive correction for Hard Bounce/Sine Fold/Sawtooth Fold is
also retained: with neutral High Cut/Treble/Tone, the original is exactly dry,
while the generic fallback incorrectly adds 2.356 dB. At nonneutral High Cut,
the original has real coloring, so that bypass is not broadened. Only 3RD
RUMBLE changes in its bank contrast, exposing 130 additional rails. Its old
fallback was compressing an existing upstream excess. Noise/Sub/OSC3 removals
do not independently explain the excess; the authored large EQ boosts and the
source/filter/output word boundaries remain part of the causal investigation.

No limiting, arbitrary gain compensation, normalization, per-preset exception
or acceptance-threshold relaxation was used. The remaining clipped and nearly
inaudible patches are **not all fixed**. Existing nine Rate18 component failures
and positive-Drive fold failures remain open. Full SDK/ARM/device/listening and
CPU qualification have not been performed for this room candidate.

## Reproduction and retention

Scalar receipts and source/resource hashes are summarized in
[the R7 validation record](../validation/level-cascade-fixes-r7.json). Exact
controls, original snapshots, original-instruction drivers and private clock
receipts remain under `private/level-cascade-next/`. The V3 cohort is retained
there as an explicit private regression resource, alongside unchanged V1/V2
and envelope V4 cohorts. Firmware, tables, snapshots and audio stay excluded
from publication. Completed DSP Lab workspaces, generated audio and disposable
binaries are removed; unique recipes and small scalar evidence are retained.

The standard extractor's default V1 output remains byte-identical. Optional
`--room-runtime` produces V2; adding `--room-clock-receipt` consumes a qualified
local 48-kHz original-clock receipt and produces V3. The native resource test
accepts the explicit effects, filter and envelope paths; no-argument execution
checks only missing-resource admission and does not claim actual-resource
qualification.
