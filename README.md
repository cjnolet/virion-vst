<h1 align="center">
  <img src="mpc-skin/assets/virion-logo.png" alt="FreqHeads Virion" width="520" />
</h1>

Virion brings the character of the Access Virus TI2 to x86 and ARM with a ground-up
native rewrite of its synthesis engine. DSP emulators like OsTIrus spend part
of the CPU budget reproducing the original processor's instructions in
software. Virion is designed to spread synthesis work efficiently across
threads and cores, with the goal of leaving more headroom for the rest of your
session.

## Plugin platforms

### Akai MPC Standalone

The MPC Standalone plugin runs the Virion engine in an MPC-native touchscreen
skin. It includes the 256-preset EDM library, user preset browsing and Q-Link
assignments. The package includes ARM32 and ARM64 binaries.

- **Install and play.** On a supported device with MPC OS 3.10.1 or later, copy
  **FreqHeads - VST - Virion** into **VST2 Plugins** on a mounted MPC drive,
  enable External Plugin Support, and load Virion as an instrument.
  [MPC Standalone user guide](mpc/Virion/README.md#install)
- **Build from source.** Use the MPC Plugin Builder SDK and
  `scripts/build_mpc.py`. The packaging workflow uses the pinned DSP Lab
  dependency and compatible local TI2 resources.
  [MPC build and verification](mpc/Virion/README.md#build-and-verification)

### Desktop VST3

Virion VST3 runs the same synth engine in a desktop DAW. It provides the
native factory sounds, optional resource-backed EDM programs, MIDI input,
automation, host tempo sync, and patch state recall. It uses the DAW's generic
plugin editor.

- **Install and play.** Build or obtain the `Virion.vst3` bundle, place it in
  your DAW's VST3 plugin location, and load Virion on an instrument track.
  [Desktop VST3 user guide](desktop/README.md#install-and-play)
- **Build and validate.** Use CMake, the Steinberg VST3 SDK, and the pinned DSP
  Lab dependency. CTest runs Steinberg's plugin validator.
  [Desktop VST3 build guide](desktop/README.md#build-from-source)

## Shared engine and presets

The shared engine provides resource-backed oscillators, filters and envelopes,
modulation, stereo effects, sample-accurate events, and native preset
persistence. It reads Virus TI SysEx and MIDI banks. TI2 playback remains
approximate. Firmware and personal-use resource tables stay local.

### TI2 compatibility scope

Virion is a **Single-mode instrument: one patch per plugin instance**. The target
is the complete TI2 Single-mode synthesis, modulation, effects, arpeggiator and
performance feature set. **TI2 Multi mode and multitimbral part routing are not
planned requirements**; load separate Virion instances on separate host tracks
when you need several patches. This does not limit polyphony or Unison within a
patch.

Features that require external audio input, such as vocoder, input follower,
external-input FM/ring modulation and the Atomizer input workflow, are outside
the target. All other Single-mode capabilities remain in scope. **This is the
compatibility target, not a claim that the current build implements it fully.**
See [current implementation work and remaining gaps](docs/research/ti2-capability-completion.md)
and the [MPC user guide](mpc/Virion/README.md#single-mode-and-multiple-instances).

## Signal chain

```mermaid
flowchart LR
    M[MIDI and patch controls] --> V[Oscillators, sub and noise]
    V --> F[Two routable filters]
    F --> A[Voice amplitude and pan]
    A --> S[Voice sum and main gain]
    S --> X[Stereo effects]
    X --> O[Output guard]
    E[Envelopes, LFOs and modulation matrix] -.-> V
    E -.-> F
    E -.-> A
```

The filters support serial, parallel and split routing. Oscillator modes,
unison and effects depend on the patch; the native effects include distortion,
chorus, delay and reverb, with additional profile-dependent modes. Resource-backed
TI2 profiles add a part output high-pass whose placement depends on the insert;
supported modern distortion runs before that high-pass, with Patch Volume
after the nonlinear insert. Current level/quietness corrections and remaining
limitations are recorded in [the level investigation](docs/research/level-cascade-fixes-r2.md). This describes the
current native implementation, not complete Virus TI signal-path equivalence.

## Build and audition the shared engine

Requires Make, a C++17 compiler, Python 3, and the pinned
[DSP Lab dependency](docs/DSP_LAB.md#install-the-experiment-tools). The CLI
build runs without firmware or a plugin SDK.

```sh
make all test demo
```

Listen to `build/virion-engine-pad.wav`, `build/virion-engine-pluck.wav` and `build/virion-engine-motion.wav`. Each includes effect tails. See [engine controls, preset tools, CPU implications and integration](docs/engine.md).

The CLI demo presets are `init`, `pluck`, `pad`, `bass`, `brass`, and `motion`.

```sh
./build/preset-tool save motion build/my-patch.virion
./build/render-demo build/my-patch.wav build/my-patch.virion
```

New `.virion` files use the sparse `VirionPatch 3` format: they store only
settings that differ from the format's frozen defaults. Older v1/v2 presets
remain readable. On MPC, copy `.virion` files into `Virion/Patches/` at the
root of any mounted MPC drive, alongside supported `.syx`, `.sysex`, `.mid` and
`.midi` banks. Subfolders are scanned recursively when the plug-in starts; each
patch inside a MIDI or SysEx bank becomes an individual User entry. The filename
supplies a native preset's browser label; native presets appear in the User and
Uncategorized filters. Presets named `Empty` or `Other / Empty` are ignored
when the library loads (case-insensitive, with surrounding whitespace ignored);
they are not included in preset lists or counts. TI presets tagged **Input** or
**Vocoder** in either category, or with Input Mode or Vocoder Mode enabled, are
also excluded before import and host registration. Dormant input selection and
vocoder settings do not exclude an ordinary synth patch. Preset lists sort alphabetically
by the full displayed `Category / Name`, using the first valid category, with
case-insensitive ordering. Original bank IDs remain the identity used by saved
states; host menu positions follow the displayed order. See the
[MPC user guide's preset compatibility limitations](mpc/Virion/README.md#preset-compatibility-limitations).

## Import native Virus TI patches

```sh
./build/preset-tool list-virus /path/to/bank.syx
./build/preset-tool report-virus /path/to/bank.mid 0
./build/render-demo build/imported.wav /path/to/bank.mid 0
./build/preset-tool extract-virus /path/to/bank.mid 0 build/original.syx
```

Raw SysEx and MIDI banks load directly, with both TI checksums validated and all original parameters retained for lossless export. Playback is approximate and reports unsupported features. See [formats, mapping and limitations](docs/virus-sysex.md).

## Progress

- Parsed the supplied TI, TI2, and Snow update containers and complete DSP boot command streams.
- Reconstructed initial P/X/Y/shared DSP memory maps.
- Identified linear interpolation and a two-stage biquad filter structure through static instruction analysis.
- Recreated exponential and square-root lookup tables from formulas: all 130 entries match the inspected TI2 firmware exactly.
- Added native interpolation/biquad reference code and analytic signal checks.
- Designed six desktop pages and standalone MPC touchscreen concepts using the **Virion** name.
- Implemented an original native synth engine and deterministic offline WAV renderer, with automated audio and lifecycle checks.
- Added multimode serial/parallel filters, filter/modulation envelopes, LFO/matrix modulation, stereo effects with post-release tails, native preset persistence and six factory patches.
- Added native Virus single/bank parsing, MIDI extraction, lossless source export and partial native-engine translation.
- Verified filter responses, sample-accurate events, effect impulses/decay, preset round trips, and zero render/event allocations.

See the [DSP findings](docs/research/virion-dsp-findings.md) and [recorded verification](docs/research/verification.json). The [MPC skin](mpc/Virion/README.md) has real parameter bindings; generated concept images remain separate design references.

## Run native checks

Requires a C++17 compiler:

```bash
mkdir -p build
g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic research/verify_native.cpp -o build/verify-native
./build/verify-native
```

The executable runs analytic checks and prints two generated lookup tables. It does not run the original firmware.

## Reproduce firmware comparison

Requires Python 3.9+, g++, and your own compatible firmware archive:

```bash
python3 research/verify_analysis.py /path/to/Access-Virus-Ti.zip
```

The full check compares all 130 generated lookup entries with the supplied image, parses all three model command streams, and rejects malformed inputs. Firmware working copies use a temporary directory. The recorded results apply to the inspected release, whose embedded version text is 5.1.7.00.

## Repository contents

| Path | Contents |
| --- | --- |
| `desktop/` | VST3 instrument adapter, CMake build and desktop user guide |
| `mpc/Virion/` | MPC Standalone adapter, touchscreen skin and device guide |
| `include/virion/` | Portable voice engine, DSP, effects, patch schema, native preset I/O and factory patches |
| `tests/`, `scripts/` | Signal/lifecycle/preset checks, WAV renderer and preset CLI |
| `docs/engine.md` | Build, controls, CPU implications and host integration contract |
| `research/` | Reproducible parsers, native reference components, validation, upstream source manifest |
| `docs/research/` | Findings, initial inspection, loader metadata, validation results |

## Next milestones

1. Expand desktop DAW qualification and test resource-backed project recall across hosts.
2. Continue validating the MPC Standalone wrapper, touchscreen skin, and audio
   deadlines on supported hardware.
3. Expand oscillators and improve discrete parameter transitions and voice-steal crossfades.
4. Continue tracing Virus filter coefficient generation, scaling, rounding and oscillator parameter mappings.
5. Compare single oscillator/filter patches with a running reference engine before claiming sound compatibility.
6. Expand Virus parameter translation and remaining synthesis modes, modulation and effects incrementally.

Firmware, waveform dumps, raw disassembly, compiled binaries and downloaded
vendor source are excluded from this repository. The [EDM preset library](presets/README.md)
contains the two TI MIDI banks used by the MPC plugin and CLI research.

## TI2 comparison and engineering checkpoints

See [comparison/README.md](comparison/README.md) for shared native/MIDI stimuli,
24-bit exports, explicit Ostirus parameter mappings, audio difference reports
and repeated CPU benchmarks. Triangle oscillators are also available. These tools
do not establish complete TI2 synthesis/preset compatibility or CPU savings at
equivalent sound. Firmware and downloaded reference software remain local.

Current validation, CPU baselines and outstanding compatibility work are recorded
in [the comparison checkpoint](docs/comparison-status.md).

The [Single-mode capability checkpoint](docs/research/ti2-capability-completion.md)
covers recovered velocity controls, matrix initial-phase routing, independent
Unison LFO phase and legacy TI patch upgrading. The
[100-investigator CPU study](docs/research/cpu-shared-work-100.md) records
exact-output checks, mixed timing results and the preset-buffer survey. See the
[complexity meter and note budget](docs/research/patch-capacity.md) for the
difference between polyphonic note slots and Unison synthesis voices.

The [100-investigator patch-level campaign](docs/research/level-parity-100.md)
covers all 256 EDM presets and 44 eligible user presets. Its
[gain and Cabinet investigation](docs/research/level-cascade-corrections.md)
retains supported control-law corrections and connected headroom regressions;
the DSP candidates remain isolated and are not a qualified release.

The resource-backed Phaser runs at 48 kHz on the
shared effects bus, with imported controls and project restoration. It requires
the optional private `ti2-phaser.bin` resource and the published DSP Lab revision
pinned in `requirements-dsp-lab.txt`. See [Phaser integration and limits](docs/research/ti2-phaser-integration.md).

The [continued level investigation](docs/research/level-cascade-fixes-r8.md)
corrects imported Tape dry gain and EQ Mid Gain modulation units, and preserves
newer room resources during builds. It retains the complete 300-preset results,
including additional clipping and the separate Phaser-resource cascade; the
remaining quiet and clipped patches are not all resolved.
The [R9 continuation](docs/research/level-cascade-fixes-r9.md) corrects the
ordinary imported EQ/output-high-pass order and the classic mono-LFO Key Follow
clock. Its 300-preset replay reduces near-rail samples from 64,714 to 57,792
without increasing clipping in any occurrence. Longer captures retain periodic
quietness and headroom failures; these changes do not establish complete TI2
level or waveform parity.

The [Rectifier continuation](docs/research/level-cascade-fixes-r10.md) also
corrects its active-EQ stage order at 48 kHz. The combined 300-preset screen
reduces near-rail samples to 48,017, about 26% below the prepared baseline,
with no increased clipping per occurrence. Level regressions and the remaining
BloopChat/filter/modulation dependencies are retained and investigated.

The [current-main integration check](docs/research/level-cascade-publish-integration.md)
preserves the newer Classic delay/Bit Reducer corrections and records a fresh
combined 300-preset replay.

The [100-agent firmware experiment campaign](docs/research/edm-experiment-campaign.md)
records actual TI2 instruction/data-flow findings, checked native fixed-point
kernels and a verified unison import correction. The standalone recovered math
is not yet integrated into complete native voices; full EDM sound matching remains
unfinished.

The [default preset library](presets/README.md) now contains both TI EDM banks
and an index of all 256 patches. Native playback remains pending validation.

Native expansion now includes oscillator 3, stereo unison, ring/FM/sync,
a six-slot modulation matrix, a sample-based 100-slot wavetable player, classic spectral
morphing, and a native TI-pattern arpeggiator. Both default MIDI banks parse in
C++ without Python. These components do not yet make all EDM patches play with
correct TI2 sound: complete parameter conversion and several oscillator/effect
models remain unfinished. Sampled wave resources stay local under their
personal-use terms. See [sample archive findings](docs/research/sampled-wavetables.md).

The arpeggiator always follows the host BPM, including imported presets. Its
CLOCK control selects the rhythmic subdivision, not a separate tempo. The old
local BPM/sync fields remain in saved presets for compatibility but are unused
by playback and have no controls on the ARP pages. If the host supplies no
valid tempo, the plugin uses its safe 120 BPM transport fallback.

The regular AMP and filter ADSRs use the recovered TI2 envelopes when the
envelope tables are installed. Fresh SysEx imports retain the original attack,
decay, sustain, slope and release controls. Full EDM sound parity remains
unfinished. See the [amplitude envelope report](docs/research/ti2-envelope-integration.md)
and [filter-envelope report](docs/research/ti2-filter-envelope-integration.md).

The [recovered classic filter integration](docs/research/ti2-filter-integration.md) now
implements all eight main filter-1 modes and all four filter-2 modes, including
recovered analog control/sample kernels. All 256 EDM presets have been compared;
full sound parity remains unfinished.

The separate [100-agent filter/LFO/envelope campaign](docs/research/ti2-filter-lfo-envelope-campaign.md)
records completed audits, tested corrections and remaining runtime proof gaps.

The [new 100-agent five-domain campaign](docs/research/ti2-five-domain-campaign.md)
adds clean JIT cutoff validation, reference-fault checks and MPC ADSR editor
reconciliation, with separate modulation/effects audits and explicit parity limits.

## DSP experiments

Development measurements use [FreqHeads DSP Lab](https://github.com/freqheads/dsp-lab).
See [experiment setup and usage](docs/DSP_LAB.md) for the pinned installation,
existing commands, and contribution guidance. Released plugins install normally
without DSP Lab.

Developer reference: [shared runtime DSP integration](docs/RUNTIME_DSP.md).
