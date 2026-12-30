# EDM and User preset parity

The campaign renders all 256 EDM presets and 256 distinct presets sampled
from the user's Virion patch directory. Empty patches and programs requiring
external audio are excluded. Five hundred distinct investigators completed
verified reviews. The final audit covers each of the 512 programs once.

The reference comparison uses the local OsTIrus/TI2 engine, identical three-note
events, 48 kHz, 256-frame blocks, and raw audio at offset zero. Each original
render passed both DSP memory mappings, full 512-value program readback, and
emulator fault checks. The baseline uses Virion `86c8168` and DSP Lab
`7fdcc3e4ae6e773a8223a68c13a86b2e2f5671ad`.

## DSP corrections

- Clocked Classic Simple folds the nominal delay to the measured Classic delay
  storage limit at 44.1 and 48 kHz. Original first returns on Sr.Goo M and
  Pheonix are 18,001 and 24,001 frames. The native returns are 18,000 and
  24,000 after the correction, down from 36,000 and 96,000.
- Selective Classic Simple and Ping Pong use the recovered Send weights. The
  original keeps unity before the first echo at raw Send 90. The old native
  selective path attenuated that window by 10.712 dB with a stationary route.
  Tests cover Simple, all four Ping Pong modes, Send zero and the endpoints,
  with separate Pattern, Tape, native-authored and absent-table cases.
- Imported Bit Reducer applies Patch Volume after the insert. A nonzero
  smoothed Mix or a Distortion Mix route enables that order. An unrelated
  effect route at Mix zero preserves the existing gain path. Scream Att loses
  all 467 prior near-rail samples in the frozen run.

The original combined replay on `86c8168` passed the full native suite.
Of 512 renders, 469 were byte-identical to stock. Held spectral error
improved on 27 programs and increased on 16. There were 45 near-rail
programs, down from 46, and total near-rail samples rose from 80,691
to 80,776. The two Pheonix occurrences account for 552 added samples
with the clock fix. Pre-Delay audio is identical in that contrast.
Bypassing the routed Rate Reducer or neutralizing its two Drive routes
clears the crossings. The first-echo timing and the reducer behavior
are independently measured.

## Main integration check

The native suite and a fresh 512-program replay passed on the DSP sources
from `3e9a837`. The following browser commit `d4264a9` preserved those sources,
the renderer, and the native build inputs. The added selective Send regression
passed on the integrated checkout at 44.1, 48 and 96 kHz.

The replay changes the same 43 programs and preserves exact PCM for the
other 469. Held spectrum improves on 27 programs and worsens on 16.
Held level improves on 29 and worsens on 14. The number of near-rail
programs falls from 46 to 45, with no new near-rail programs. Total
near-rail samples rise from 80,696 to 80,781. The replay reproduces
123 to 399 near-rail samples on each Pheonix occurrence and 467 to
zero on Scream Att. The remaining regressions are included in the
qualification results.

The integration replay receipt has SHA-256
`673027943da0600f4541e9c28c5defa3ef30af9b7bf0386e8f1fcc50d83e15ac`.

## Room and saturated Split

The Room prototype matches all three tested TI2 loop words across 78 loaded
Size and Damping controls. Everest HS comes 4.61 dB closer during sustain
and retains a 15.26 dB held level deficit. The return timing remains separate.
Small Room and Hall begin 274 and 102 samples after dry onset in the 48 kHz
original controls. Virion begins after 1,427 samples for both. In the matched
Airwave stage experiment, the extra crossings start after Room and disappear
with Distortion Off or flat EQ. BloopChat loses release energy at Size zero
and shows the opposite response when Size is raised to 64.
[Room loop prototype](edm-mixed-parity-round3/room-loop-coefficients.patch)

The Split prototype restores identical center outputs on dry FrancaisSV with
Hard voice saturation at 44.1 and 48 kHz. The hard-panned OSC2-only control
with Sub Volume zero still measures 5.26 dB quiet on the right at 48 kHz.
The measured panning correction improves four of eleven authored spectra and
worsens seven, with aggregate rails unchanged. Removing Room, Phaser or Delay
from the largest affected programs leaves a residual in the dry Split path
that changes with Spread. These remain research patches.
[Saturated Split prototype](edm-mixed-parity-round3/saturated-split-pan.patch)

The sealed investigator audit has SHA-256
`100a6ae5f8aa348de5d61a6a8196d281419c12a7504d5c10d7e4d8d0778e40fe`.
The frozen combined patch has SHA-256
`1bdb44e309f50022570ba8396f7c94ef718b034ed003d83ae14cfe30c4c0fe3e`.
