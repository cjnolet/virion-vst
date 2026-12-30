# Native Virus TI SysEx patches

Virion loads native Access Virus single-patch dumps directly from `.syx`/`.sysex`
banks and Standard MIDI Files (`.mid`/`.midi`). It preserves every original parameter for
lossless SysEx export and translates a documented subset to the native engine.

**File compatibility is not sound compatibility.** Translated playback uses
approximate Virion DSP and scales. The importer connects classic morphs, sampled
wavetables, unison, hard sync, ring modulation, oscillator 3 and the native arp.
Complete sound equivalence for HyperSaw, Wave PWM, grain/formant and Virus
FM-source behavior remains unverified.
Unsupported modes and routes produce warnings. Sound equivalence remains unverified.

Virion targets TI2 **Single mode**, one patch per instance. Multi mode and
multitimbral part routing are intentionally excluded; use separate instances
for multiple patches. External-audio-dependent features, including vocoder,
input follower, external FM/ring inputs and Atomizer's input workflow, are also
outside the target. Other Single-mode gaps remain implementation work, not
additional exclusions. See the [capability checkpoint](research/ti2-capability-completion.md).

Unison LFO Phase imports from canonical byte 507, including legacy byte 100
through the program upgrade view. The native control stores 0–127 with 64
neutral, and displays −64 to +63. It drives independent lane modulation rather
than oscillator initialization. Original source bytes remain unchanged on
SysEx export. Native presets saved before this field was introduced load its
neutral value. See [LFO behavior](engine.md#lfos-and-modulation) for current
qualification limits.

## Usage

```sh
make all test
./build/preset-tool list-virus /path/to/bank.syx
./build/preset-tool report-virus /path/to/bank.mid 0
./build/render-demo build/imported.wav /path/to/bank.mid 0
./build/preset-tool extract-virus /path/to/bank.mid 0 build/original.syx
./build/preset-tool convert-virus /path/to/bank.syx 0 build/translated.virion
```

Indices are zero-based file order, not the program byte. MIDI format 1 uses track
order then event order. `extract-virus` exports one original single as raw SysEx;
all parameters, names, device, bank and program are preserved. Unedited standard
dumps round-trip byte-for-byte. Interleaved real-time transport bytes are removed.

`convert-virus` saves mapped native controls as sparse `VirionPatch 3` files,
omitting settings equal to the format's frozen defaults. Native preset loading
identifies the header and still accepts legacy v1/v2 files. Keep the source bank
or an extracted `.syx` for unmapped parameters and future improvements. Native
`.virion` settings do not store the SysEx payload, patch metadata or host tempo. Direct
rendering uses the imported tempo, caps gain at 0.12 and prints warnings. Tools
overwrite outputs but reject paths that refer to the source bank, including
symlink/hardlink aliases. Parsing/translation performs allocation outside audio.

The MPC user library accepts `.virion`, `.syx`, `.sysex`, `.mid` and `.midi`
files recursively in `Virion/Patches/` at the root of any mounted MPC drive. A native file's
filename supplies its browser label, and native presets appear in the User and
Uncategorized filters. SysEx/MIDI banks retain their imported patch names,
categories and lossless original export behavior.

## Supported formats and validation

| Structure | Behavior |
| --- | --- |
| 267-byte classic single | Two parameter pages, one checksum |
| 524-byte TI/TI2/Snow single | Four parameter pages, two checksums |
| Raw concatenated SysEx | Loads valid singles; counts skipped non-single messages |
| SMF format 0/1 | Reads F0 events and fragmented F7 continuations; skips channel/meta events |
| Multi/arrangement | Extracts embedded singles; Multi settings are intentionally unsupported. Use one Virion instance per patch. |

Manufacturer/family/command, device ID 0..16, 7-bit data, lengths, checksums and
termination are checked. Corrupt singles fail the entire bank load atomically.
Checksum-less dumps and MIDI format 2 are rejected. Standalone SMF F7 escape
events are skipped. Normal MThd/MTrk chunks and end-of-track markers are required.
Limits are 8 MiB per file, 4096 patches, 256 tracks and 4096 bytes per message.

| TI message offset | Field |
| --- | --- |
| 0..4 | `F0 00 20 33 01` |
| 5, 6, 7, 8 | Device, command `10`, bank, program |
| 9..264 | 256 classic parameters (pages A/B) |
| 265 | Sum of bytes 5..264 modulo 128 |
| 266..521 | 256 TI parameters (pages 6E/6F) |
| 522 | Sum of bytes 5..521 modulo 128, including the first checksum |
| 523 | `F7` |

Classic messages end at 266 with F7. `VirusSingle.parameters` removes embedded
checksums and stores the 256 or 512 parameters in page order. The ten-byte name
starts at parameter 240. Display sanitization leaves stored bytes untouched.
These are noncryptographic MIDI error checks.

## Initial playback mapping

| Section | Native controls |
| --- | --- |
| Oscillators | Classic spectral morphs, sampled TI wavetables, mix, independent pitch/width, oscillator 3, detune, square/triangle sub/noise, sync/ring, unison |
| Filters | Cutoff/link, resonance, serial 4/6 and parallel, balance, modes, envelope/keyfollow depths |
| Envelopes | Amplitude/filter ADSR and TI envelopes 3/4 |
| LFOs | Three playback LFOs, including clocks, sample and glide, spectral waves, dedicated depths and Assign destinations |
| Matrix | Six original TI slots, each with three destinations and independently signed depths |
| Effects | Approximate chorus, delay/sync/feedback, distortion and TI reverb controls |
| Common | Name, device/bank/program, transpose, pan, calibrated patch volume, amp-velocity sensitivity and tempo |
| Arpeggiator | Stored mode, pattern, octave/hold/clock/tempo/length/swing and 32 user steps |

TI arpeggiator playback uses the stored mode at B:15 in 512-byte version 11
and later presets, and at B:1 in older presets. An Off mode can retain a
pattern. Pattern 0 selects the saved User sequence.

TI imports retain all six source ordinals and 18 destination/amount pairs.
The matrix uses up to six slots with three targets per slot. Automatic mode
chooses the TI representation for full TI imports and the native representation
for native presets and 256-byte Classic imports. An explicit selection switches
which six slots play while preserving the other representation's saved values.
Sources include MIDI controllers and pressure, envelopes, all three LFOs,
key follow, velocity, random, arpeggiator and constants. Dedicated LFO depths
and matrix assignments share the oscillator, filter, envelope and effects
controls. The dedicated LFO controls in Classic imports also stay outside the
matrix. Earlier native preset files load their other settings and discard old
flat `mod0` through `mod31` assignments. New saves store only grouped routes.
Physical scaling, envelope and trigger rules, and feedback within matrix depth
routes use native approximations. Classic FM supports the documented internal
modulators. Its depth transfer and the short-attack Punch response are
approximated. A nonzero static Classic FM amount on the ordinary noncoupled
internal-source path is applied without requiring a modulation assignment.
Hardware audio-input FM modes retain their stored selection. See the
[control-fidelity results](research/edm-parity-round4.md) for the measured
improvements, regressions and remaining scope.

Every report states that playback is approximate and counts unmapped bytes.
This count includes reserved/inactive bytes and is not a missing-feature count.
Warnings are not an exhaustive list of every unsupported control. All original
bytes remain in `VirusImport.source`, regardless of translation coverage.

Approximate scales for raw value `v` include cutoff `20*2^(10*v/127)` Hz, ADSR
time `0.001*(2^(14*v/127)-1)` seconds, Q `0.5+9.5*(v/127)^2`, detune `100*v/127`
cents, width `0.5+0.45*v/127` and LFO rate `0.01*4000^(v/127)` Hz. Linked cutoff 2
uses cutoff 1 times `2^((v-64)/12)`. These are musical design choices, not recovered
Virus transfer functions. FX sends become linear wet/dry fractions.

Classic morphs retain their selected spectral wave. Sampled resources for spectral
waves 3–64 and TI tables must be supplied locally; they are not bundled. Wavetable
index/interpolation, unison distribution and sync transfer functions remain
uncalibrated. Unsupported oscillator modes use a saw fallback and warn. The
importer selects native square/triangle sub shapes.

OSC 3 mode comes from byte 169. Value 0 is Off, 1 is Slave, and 2–67 select
Classic waveforms. Slave renders a separate Classic waveform at the OSC 2
mix balance, using OSC 2's effective Shape, spectral selector, pitch and
width even when OSC 2 uses an advanced model. Phase Init sets opposite
fixed phases for OSC 2 and OSC 3. Bytes 170–172 supply separate volume,
coarse tuning and fine detune in Classic mode. See the
[oscillator signal-chain verification](research/ti2-oscillator-signal-chain.md)
for firmware comparisons and remaining approximations.
A Classic source imports as Off when its volume is zero and no Soft Knob,
matrix route or assignable LFO can raise it. Virion keeps the imported waveform
and tuning settings. Older native presets without a mode field show Off under
the same conditions and retain their independent OSC 3 playback behavior.
All eight Filter 1 modes and all four Filter 2 modes retain their SysEx
identities. The [recovered filter resources](research/ti2-filter-integration.md)
supply the classic filter coefficients and the four analog ladder modes.
Version 8 adds the complete 15-choice Saturation Curve selector for
classic-filter patches. Saturation acts on Filter 1's output. The Oscillator
Volume control also sets its drive or cutoff, depending on the curve. The
three Follow choices track the played note and patch transpose. The analog
ladder uses a distinct saturation transfer, driven by the same Oscillator
Volume value on TI imports.

In Serial 4 and Serial 6, Filter 2 follows Filter 1 with a dry feed and
Filter 1 tap governed by Filter Balance. In Parallel, both filters receive the
same source mix. In Split, oscillator 1 and its sub feed Filter 1, and
oscillator 2, FM, oscillator 3 and noise feed Filter 2. With Cutoff Link on,
the original Filter 2 cutoff value acts as a relative offset. With Link off,
it acts as the absolute cutoff. Version 8 applies the live Routing choice
with any Saturation Curve, including Off. Analog ladder playback requires
at least version 2, and analog Split requires version 8.

Patch-volume settings use the [measured TI2 sine-output curve](research/ti2-volume-calibration.json).
This replaces the previous linear gain approximation. Amp velocity raw 64 is
disabled as observed in the reference; nonzero depths use a native linear curve.
These changes do not establish full envelope/gain/filter equivalence.

For the tested TI2 OS5.1.7 path, unison raw5/6/7 clamps to six native lanes, matching
the traced setter/allocator and byte-identical reference endpoint renders. Other
firmware profiles remain unvalidated; native-authored presets still support eight
lanes. [Evidence](research/ti2-unison-count-verification.json).

## Verification and provenance

Synthetic test vectors cover independent fixed checksums, all truncated lengths,
corruption of both checksums, high bits, banks, MIDI fragments, exact round trips,
translation reports and rendering. CLI tests compare direct MIDI import against
native conversion and verify source overwrite guards. The explicitly selected
TI EDM MIDI banks are bundled; firmware and sampled waves remain local.
All 256 patches have native import/resource-binding/serialization integration
checks. [Twelve calibrated reference comparisons](research/edm-native-comparison.json)
still show substantial sound differences. Full sound validation remains pending.

Protocol facts and parameter encodings were checked against primary sources at
gearmulator revision `f309d6754e9243e902181c74dc773a139732995c`:

- [TI packet and parameter definitions](https://github.com/dsp56300/gearmulator/blob/f309d6754e9243e902181c74dc773a139732995c/source/axel/osTIrusJucePlugin/parameterDescriptions_TI.json).
- [Single dump construction](https://github.com/dsp56300/gearmulator/blob/f309d6754e9243e902181c74dc773a139732995c/source/axel/virusLib/microcontroller.cpp), `createSingleDump`.
- [Checksum defaults](https://github.com/dsp56300/gearmulator/blob/f309d6754e9243e902181c74dc773a139732995c/source/axel/virusLib/microcontroller.h), `calcChecksum`.

The interoperability parser and translator are original implementations; no
third-party implementation code or vendor DSP/waveform data is bundled.

### Ordinary Classic delay

The ordinary implementation corrects imported Classic Simple and
2:1 fallback delay: a mono arithmetic-mean send, shared full-period feedback,
a half-period right tap for2:1, raw/128 feedback and the existing resource-backed
Simple send curve shared by2:1. Native-authored, Tape/other families, other modes,
Expanded, research and explicitly routed delay processors retain their paths.
For imported selectively routed Classic delay, Tape Bandwidth also stays
inactive; native-authored, Expanded, research and Tape paths keep their existing
bandwidth behavior. No fields, parameter IDs or saved controls change.
Full-patch regressions and the upstream output-highpass idle DC floor are retained;
color/modulation and whole-chain parity are not established. See the round2 delay
research report. Authored Classic pulse controls seeded with196's clock force
family0; actual factory196 is Tape family1 and stays unchanged.

### Imported Noise Volume

With original mix and envelope resources and TI modulation enabled, Noise Volume
uses the recovered auxiliary control curve after its existing matrix offset and
clamp. Native-authored or missing-resource paths retain their linear fallback.
This corrects the control response without changing noise generation, Noise Color,
filter routing, phase, note admission, saved controls or parameter IDs. Independent
amount/note/color and matrix controls support the mapping; absolute colored-noise
levels and full-patch source/filter/envelope differences remain under investigation.
All bank regressions are retained in the [round4 report](research/edm-parity-round4.md).
