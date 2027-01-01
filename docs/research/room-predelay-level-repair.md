# Room predelay admission and remaining level failures

The local correction keeps imported Room reverb on its native stream when a
matrix route changes **free Predelay**. It improves BloopChat substantially,
but is **not release-qualified**: longer captures expose a connected Character
clipping case. Existing clipped and quiet presets remain unresolved. The code
and every regression are retained together for continued repair.

Baseline: `da015123d3e9b770137a1b5746238d43a6b1eea6`, shared native DSP, published
DSP Lab pin `a5805e7b7645f9d62a6ecd4030991bab52bf9edf`. No preset gain, limiter,
normalization, importer, parameter, schema, resource or device change is made.

## Correction

BloopChat routes Arpeggiator and Mod Wheel to destination 111, Predelay. Its
Room Mix is fully wet. Previously, a nonzero offset rejected the native Room
and selected the portable reverb, changing algorithms during modulation.

Ordinary Mode 1 now shares the existing Mode 2 free-predelay treatment. The
Expanded Mode 1 branch also accepts that already-projected free-time control.
The existing Room stream and its history are retained. Synced modulation,
other receiver guards, resource/rate admission and integer raw-time
quantization keep their existing contracts. This does not claim recovery of a
new continuous fractional receiver or every reverb mode.

A static census checks all 300 retained fixtures: 256 EDM and 44 sampled user
presets, with the existing input/vocoder/empty exclusions. Only BloopChat
assigns destination 111 in any matrix leg or either freely assignable LFO.
This is a control census, **not a new 300-preset audio qualification**.

## Paired measurements

The short recipe is 48 kHz, block 256, 262,144 frames, notes 48/55/60 at
velocity 100 from frame 65,536 through 196,608. All metrics use offset zero,
unmodified levels and no fitted alignment. Actual original initial/final
512-byte readbacks, two MMU mappings, zero emulator faults and exact golden
sine calibrations pass. Stock original output also matches its retained hash.

| BloopChat, full short window | Before | Corrected | Original |
| --- | ---: | ---: | ---: |
| RMS, dBFS | -32.448 | -22.355 | -17.369 |
| Near-rail channel samples | 0 | 0 | 0 |
| Level difference from original, dB | -15.079 | -4.986 | — |
| Unfitted spectral magnitude RMSE, dB | 15.615 | 5.305 | — |
| Envelope RMSE | 0.12318 | 0.09868 | — |
| Unfitted waveform SNR, dB | -0.199 | -1.151 | — |

The level improves 10.093 dB, while waveform SNR worsens. Neither better
average level nor spectral error establishes complete sonic parity. Both
matched route-depth-zero controls are retained. The other 17 checked presets
remain whole-WAV byte-identical, including their existing rail observations:
LA BASS4FZ 41,332; Beam KS 9,991 in each occurrence; BodyROX 21; E.D.M UXS 462.

## Exposed clipping and causal follow-through

Twenty-second captures hold the same three notes until frame 720,000 and
retain the complete tail to frame 960,000. A second condition raises Mod Wheel
at frame 240,000 and returns it to zero at 480,000. Original and baseline have
zero near-rail samples in both conditions. Corrected output has **16 stock
and 17 wheel-condition samples**. Stock level error improves from -13.234 to
-2.478 dB; the wheel condition improves from -12.462 to -1.654 dB.

An observational build reproduces the entire stock WAV exactly with its
observer both disabled and enabled. DSP Lab's SPSC queue records all 960,000
frames at five native boundaries, without drops. The Room output has no
near-rails and peaks at -2.534 dBFS. Character input equals that output
exactly. All 16 stock final observations first appear at **Character / Analog
Boost output**, starting at frame 332,590; final preclamp output is identical.
The Room input separately exceeds its normalized word interval in 4,730
channel samples. This locates native boundaries, not the original bus law or
the ultimate faulty stage.

A matched original/native intervention sets only Analog Boost Amount to zero.
It removes all 16 corrected native observations, as well as retaining the
original's zero count. Authored Character is **not disabled in production**.
The cause may include upstream input, wet-return shape/history and Character
interaction; these captures do not justify changing a proven given-input
transfer or adding attenuation. The supported admission correction is retained
while this cascade remains open.

## Other quiet/clipped branches

Fresh CLASSICARP originals change only Filter 1 model. Its roughly 17–20 dB
short-window deficit survives Classic LP, Analog 1 and Analog 4, so adding an
Analog 2 gain correction is unsupported. Earlier long-cycle LFO/EQ evidence in
[R9](level-cascade-fixes-r9.md) remains applicable: this is not a constant
missing-gain diagnosis. LA BASS4FZ's current native filter-bypass intervention
does not remove its rails; EQ/Character and their connected input require
further recovery. No authored effects are removed to hide those failures.

## Verification and retained evidence

The public authored Room carrier regression fails against the unchanged base
header and passes with this correction, also under ASan/UBSan. Actual-resource
tests cover four Room types in ordinary and Expanded modes, free-time changes,
both clamps, zero crossings, tails, reset, other-receiver/sync rejection and
zero audio-path allocations. Expanded composition, effect bypass and 12 delay
stability cases pass. Initial launcher, missing-clock fixture and reset-oracle
failures are retained separately; the assertions and tolerances were not
weakened.

[The scalar record](../validation/room-predelay-level-repair.json) retains all
18 paired rows/regions, unfitted metrics, long captures, interventions,
calibrations, stage witnesses, source hashes and known failures. Local private
recipes and the verification-only reference adapter source/patch remain under
`private/`; firmware, tables and audio are not published. Per-case audio and
115.2 MB of stage vectors are removed. Final cleanup of owned binaries,
environment and copied instrumentation is recorded in the adjacent validation
cleanup receipt. Original inputs, reference libraries, historical studies and
release/rollback packages are preserved. No push, installation, MPC timing,
wrapper release or listening qualification follows from this work.
