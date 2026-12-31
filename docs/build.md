# Build Virion from source

## Desktop VST3

Install a C++17 compiler, CMake 3.25 or newer, and the
[pinned DSP Lab dependency](DSP_LAB.md#install-the-experiment-tools). Build
against Steinberg VST3 SDK 3.8.1 build 84.

Run these commands from the repository root.

```sh
git clone --branch v3.8.1_build_84 --recurse-submodules \
  https://github.com/steinbergmedia/vst3sdk.git ../vst3sdk
cmake -S desktop -B build/desktop \
  -DCMAKE_BUILD_TYPE=Release \
  -DVST3_SDK_DIR="$PWD/../vst3sdk" \
  -DPython3_EXECUTABLE="$PWD/.venv/bin/python" \
  '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build/desktop --config Release --parallel
ctest --test-dir build/desktop -C Release --output-on-failure
```

The macOS bundle is at `build/desktop/VST3/Release/Virion.vst3`. With Apple
Command Line Tools, use Ninja or Unix Makefiles. If Clang cannot find the C++
standard headers, set `CPLUS_INCLUDE_PATH="$(xcrun --show-sdk-path)/usr/include/c++/v1"`
in the build environment. You can point CMake at an installed DSP Lab package
with `-DDSPLab_DIR=/path/to/dsp_lab/cmake`.

Set `-DVIRION_CONTENT_DIR=/path/to/Content` to package the supported local
TI2 resources. Use the host smoke test to check MIDI, automation, and state
recall.

```sh
.venv/bin/python -m pip install pedalboard mido
.venv/bin/python desktop/tests/test_host.py build/desktop/VST3/Release/Virion.vst3
```

Add `--edm` to check a bundle built with the complete EDM content set.

[Install and play Virion VST3](../desktop/README.md#install-and-play)

## MPC Standalone

Install the MPC Plugin Builder SDK, a C++17 compiler, and the pinned DSP Lab
dependency. The SDK uses Zig to build the ARM32 and ARM64 binaries.
[MPC Plugin Builder SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk) ·
[Install DSP Lab](DSP_LAB.md#install-the-experiment-tools)

Run these commands from the repository root.

```sh
.venv/bin/python -m pip install Pillow
.venv/bin/python scripts/build_mpc.py --sdk /path/to/mpc-plugin-builder-sdk \
  --target native --ti2-envelopes /path/to/ti2-envelope.tables \
  --ti2-phaser /path/to/ti2-phaser.bin \
  --ti2-equalizer /path/to/ti2-equalizer.bin \
  --ti2-analog-boost-word /path/to/ti2-analog-boost-word.bin
```

The native target checks the MPC wrapper on your computer. Native amplitude
and filter envelope controls require the extracted envelope resource. Native
amplitude velocity also requires its version-3-or-later lookup guard; validation
copies it into its test fixture. To package it for an MPC, also supply a
compatible version 8 TI2 filter table.

Native Phaser editors use original raw212–218. Wet Phaser playback and possible
Mix receivers require the private v2 Phaser resource at a 48 kHz engine rate;
missing resources or incompatible effect profiles reject playback. Fresh dry
Phaser with no Mix receiver needs no tables. Desktop content loading already
selects the 48 kHz engine and host-rate converter when this resource is present.
Older normalized Phaser automation needs remapping to the new native ranges.
Native Phaser ignores the legacy software bypass flag; use original Mix0
for dry output.

The seven EQ editors use original 0–127 coordinates, with gain neutral at 64.
Native wet EQ and possible Mid Gain receivers require `ti2-equalizer.bin` v1
and a 48 kHz engine. The EQ bypass record does not disable native EQ; set its
three gains to 64 to flatten it. Missing tables, unsupported rates, and
the research effect profile reject native wet EQ. Expanded FX retains native EQ. Desktop loads the
same resource and uses its 48 kHz core behind host-rate conversion. Old EQ
automation in dB, Hz, or Q needs remapping. See the
[native EQ contract](research/ti2-equalizer-integration.md).

Character Amount/Tune now edit original raw225/226 at 0–127, including assigned
Soft Knob destinations85/86. Native Analog Boost requires the private
`ti2-analog-boost-word.bin` resource. Both wrappers load it; MPC and desktop
select their 48 kHz core when it is available. The CLI accepts
`--ti2-analog-boost-word /path/to/resource` at44100 or48000 Hz. Missing resources
and the research profile reject native wet playback. Ordinary and expanded FX retain the native Analog Boost processor. The old grid resource
does not satisfy this guard. Original Amount0 controls dry output independently
of the legacy Character bypass record. Other Character processors, original
owner allocation and full control scheduling remain unqualified. See the
[Analog Boost integration contract](research/ti2-analog-boost-integration.md).

```sh
.venv/bin/python scripts/build_mpc.py --sdk /path/to/mpc-plugin-builder-sdk \
  --target all --package --ti2-filters /path/to/ti2-filter-v8.tables \
  --ti2-envelopes /path/to/ti2-envelope.tables \
  --ti2-phaser /path/to/ti2-phaser.bin \
  --ti2-equalizer /path/to/ti2-equalizer.bin \
  --ti2-analog-boost-word /path/to/ti2-analog-boost-word.bin
```

Find the installation ZIP under `mpc/Virion/dist/` and the validation log
at `build/mpc-validation.txt`. Run `scripts/build_mpc.py --help` through the
same Python environment to see the other resource options.

[Install Virion on MPC Standalone](../mpc/Virion/README.md#install)

## Native tools

Activate the [DSP Lab environment](DSP_LAB.md#install-the-experiment-tools),
then build the command-line tools and run the tests.

```sh
make all test demo
```

Demos are saved to `build/`. See the [engine reference](engine.md) and
[TI preset conversion tools](virus-sysex.md).

Imported TI Singles select native envelopes. Render them with `render-sequence`
and `--ti2-envelopes /path/to/ti2-envelope.tables`. `render-demo` cannot load
those resources and rejects such patches before opening its output file.

For imported presets with authored EQ, also supply
`--ti2-equalizer /path/to/ti2-equalizer.bin` to `render-sequence` at 48000 Hz.
Use `--ti2-phaser /path/to/ti2-phaser.bin` for authored wet Phaser. These
resources are private local inputs and are not included in the source tree.
