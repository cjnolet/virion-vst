# TI2 effects signal chain

The campaign started at Virion `6fcff45`. Fifty distinct investigators
reviewed firmware evidence, control mappings, native call paths, and
tests. The local investigator ledger records the assignments and findings.
The calibrated OsTIrus TI2 reference ran 77 new effect-control captures
with two DSP memory mappings, zero faults, and exact readback of all 512
program bytes. A separate input probe replayed the Atomizer cases with
two distinct synthetic channels. The firmware and extracted tables stay
in local resources.

| Effect | Change or verified scope | Remaining difference |
| --- | --- | --- |
| Distortion | The static Frequency Shifter feeds the Old Rate Reducer in the tested imported path. Cabinet follows Mint and stays audible with Distortion Off. | Several selectors still use native approximations. The original order with other wet Distortion selectors remains open. |
| EQ | The original high shelf changed an unshifted 440 Hz tone by 0.23 dB and the shifted sidebands by about 11 dB. With Old Rate Reducer active, the shelf changed the low-frequency aliases by much less. The native path now applies EQ after Ring or Frequency Shifter, and after Old Rate Reducer in the tested Shifter combination. | Ordering against the other Filter Bank and Distortion variants needs separate evidence. |
| Filter Bank Ring | Static selection runs at positive Mix without a modulation assignment. Ring uses the signed A277 carrier shared with Frequency Shifter. Tested source controls included 0, 16, 30, 60, 63, 64, 65, 68, 94 and 127. | Mix interpolates measured amplitude ratios. Phase, stereo behavior and the center waveform remain approximate. |
| Frequency Shifter | Static selection runs at positive Mix. The left and right Shape controls independently select lower and upper sidebands. A zero-depth assignment gave byte-identical original output with and without Old Rate Reducer. Switching the Ring and Shifter selectors clears the previous quadrature history. | The existing native FIR limits sideband rejection and adds wet delay. The original phase, delay, Shape law and mix arithmetic remain open. |
| Other Filter Bank modes | The existing BP VariSlope insert and previously admitted routes remain available. | Comb, Vowel and XFade still need evidence for their full controls and transfer laws. The documented Comb note index and current native Hz conversion warrant a separate original impulse study. |
| Voice Ring Modulator | The existing oscillator product and raw-50 import remain separate from Filter Bank Ring. Native voice and Split routing tests passed. | Full parity across the remaining voice saturation and routing combinations is open. |
| Rotary Speaker | Imported Rotary uses A104, currently exposed as Secondary Mix. A105 was byte-identical across its range with Rotary wet. The centered mic angle keeps a mono source centered in the native path. | Rotor speed, inertia, separate bass/horn paths, cabinet response, and balance remain approximate. |
| Character and Analog Boost | Cabinet can run independently of Distortion. The optional private 48 kHz Analog Boost grid supplies the steady A225/A226 coefficient triples. At zero Amount the insert bypasses. Native processing uses the pinned DSP Lab signed-word transfer. | The floating-point input bridge, live control timing, and full-patch gain staging remain open. Other Character profiles still differ from the firmware. |
| Atomizer | A calibrated synthetic-input probe showed stereo output while idle in the enabled mode, a clear signal change while the MIDI key was held, and a return close to idle after release. The held run repeated byte for byte. | The MPC Virion instrument exposes zero audio inputs. Its Expanded synth-bus loop is a separate native behavior. The original external-input/key path requires a host input and further loop-model work. |

The Rotary fixture measured A106–A109 with A104 wet. A110 and A111
were exact nulls on its 440 Hz fixture. These results establish control
admission and selected responses. The manual's separate bass and horn
rotors need a wider measurement. The original Atomizer mode-off fixture
was silent even with Static Input selected. Its held-key result is
therefore compared against the original enabled idle render. None of the
256 factory EDM programs enables Atomizer or external input mode.

## EDM replay

Both profiles replayed all 256 presets against the identical sealed TI2
renders at 48 kHz, 256-frame blocks, 288,000 frames, preset tempo, and
zero offset. No fitted gain, pitch, timing or normalization was applied.

| Profile | Byte-identical to baseline | Closer / farther by spectral RMSE | Near-full-scale samples |
| --- | ---: | ---: | ---: |
| Baseline `6fcff45` | 256 | — | 19,064 |
| Updated default | 247 | 7 / 2 | 17,672 |
| Updated with optional Analog Boost resource | 73 | 64 / 119 | 120,263 |

The default change had zero newly affected rail presets. Kill KS spectral
error dropped from 6.35 to 4.52 dB. Heave HS dropped from 16.95 to 11.74
dB with near-full-scale samples falling from 1,432 to 40. Hemmend JS and
ELHIHAT XM moved farther away by 0.63 and 0.13 dB. The median remained
10.16 dB. Analog Boost added 12 newly affected presets and remains an
optional research resource. The whole-instrument gain mismatch remains
visible in the reported cohort.

A separate stage trace reproduced the uninstrumented PCM hashes in six
high-rail programs. In Chip KS and Clubing KS, the input to Analog Boost
peaked at 0.983 and 0.874, respectively. Its fixed-point output was the
first stage to reach full scale, accounting for all 18,096 and 4,058
near-full-scale samples in those renders. In LA BASS4FZ, the input was
already over full scale after EQ and reached 1.098. Analog Boost raised the
near-full-scale count from 1,088 at its input to 42,310 at its output.
The reference had zero near-full-scale samples in these three programs.
These contrasts locate the extra saturation. Matching the firmware's
ingress level and adjoining stages remains necessary before promotion.

## Validation

The native and comparison suites, focused sanitizer and selector-state
tests, MIDI patch import, and the local MPC adapter passed. The adapter
exercised all 256 factory states and audio with the resource and again
without it. The optional `--ti2-analog-boost` input loads the extracted
table explicitly for a 48 kHz CLI run or package build. Neither test
fixture nor package data is required for the ordinary native build.
Physical TI2 and MPC playback acceptance remain open.
