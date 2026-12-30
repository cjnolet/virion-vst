# Virion Desktop VST3

Virion VST3 is a stereo software instrument for desktop DAWs. It uses the
same native engine as [Virion for MPC Standalone](../mpc/Virion/README.md).
Each instance plays one patch and accepts MIDI on a single event bus.
The first desktop wrapper uses the DAW's generic plugin editor and parameter
list. The touchscreen skin belongs to the MPC package.

## Install and play

1. Find the built **Virion.vst3** bundle under
   `build/desktop/VST3/Release/`.
2. On macOS, copy the whole bundle to `~/Library/Audio/Plug-Ins/VST3/`.
   Rescan VST3 plugins in your DAW, open an instrument track, and load
   **FreqHeads Virion**.
3. Play a MIDI note or send a sequence to the track. Use the host's
   **Preset** selector to choose a factory sound. The standard bundle includes
   Init, Pluck, Pad, Bass, Brass, and Motion. Use the DAW's preset commands
   to save your edits.
4. Open the host's generic editor or automation list to edit oscillator,
   filter, envelope, LFO, voicing, arpeggiator, and effect controls. Some
   controls depend on the selected model. For example, Wavetable Position
   applies to a wavetable oscillator.

The wrapper processes notes and parameter changes at their host sample offsets.
It handles velocity, sustain, pitch bend, mod wheel, common performance MIDI
CCs, and channel pressure. The arpeggiator and tempo-synced effects follow host
BPM. The plugin accepts float32 audio buffers, with a stereo output and no
audio input. The host can save and restore the entire patch as component
state, including settings outside the automation list.

## Build from source

Use CMake 3.25 or newer, a C++17 compiler, and the complete Steinberg VST3 SDK
**3.8.1 build 84** source tree. The SDK revision used here is
`3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96`. Then install the
[pinned DSP Lab dependency](../docs/DSP_LAB.md#install-the-experiment-tools)
into the repository's virtual environment.

From the repository root:

```sh
git clone --branch v3.8.1_build_84 --recurse-submodules \
  https://github.com/steinbergmedia/vst3sdk.git ../vst3sdk
cmake -S desktop -B build/desktop \
  -DCMAKE_BUILD_TYPE=Release \
  -DVST3_SDK_DIR="$PWD/../vst3sdk" \
  -DPython3_EXECUTABLE="$PWD/.venv/bin/python"
cmake --build build/desktop --config Release --parallel
ctest --test-dir build/desktop -C Release --output-on-failure
```

Add `-DCMAKE_OSX_ARCHITECTURES='arm64;x86_64'` at configure time for a
universal macOS bundle. Use a Ninja or Makefiles generator with the macOS
Command Line Tools. If Clang cannot locate libc++ in that setup, run
`export CPLUS_INCLUDE_PATH="$(xcrun --show-sdk-path)/usr/include/c++/v1"`
before configuring and building. You can also supply `-DDSPLab_DIR=...` to
use a CMake package for the pinned DSP Lab revision.

CTest runs Steinberg's validator against the built bundle. The CMake build
stages the SDK and DSP Lab licenses inside the bundle and ad-hoc signs the
macOS build for local testing.

To run the additional MIDI and state smoke test against the actual bundle,
install Pedalboard and mido into the DSP Lab environment and run:

```sh
.venv/bin/python -m pip install pedalboard mido
.venv/bin/python desktop/tests/test_host.py build/desktop/VST3/Release/Virion.vst3
```

The test checks stereo output, release, named parameter edits, instance
isolation and patch recall at 44.1, 48 and 96 kHz on the default bundle.

## Optional TI2 resources and EDM presets

The standard VST3 bundle runs without firmware or extracted tables. Its native
factory sounds work with the shared engine's portable path.

For resource-backed programs, assemble a local directory containing the
compatible Virion runtime resources and the two EDM MIDI banks under
`Presets/EDM-Soundbank-1.mid` and `Presets/EDM-Soundbank-2.mid`. Keep the
filenames used by the [MPC runtime resources](../mpc/Virion/README.md#optional-local-resources).
The desktop EDM catalog checks the waveform libraries, oscillator, envelope,
filter, effect and arpeggiator resources. Use the qualified version 8 filter
tables. The catalog offers only presets the engine accepts with that resource
set.

Set `VIRION_VST3_CONTENT_DIR` in the DAW's launch environment to read that
directory directly. Alternatively configure the build with
`-DVIRION_CONTENT_DIR=/absolute/path/to/Content` to stage the recognized files
in `Virion.vst3/Contents/Resources/Content`. Open a new host process after
changing the resource set. Components of the catalog are initialized when the
module starts and shared among instances.

Resource profiles that require the native TI2 tables run internally at
48 kHz and use Virion's streaming resampler for other host rates. The plugin
reports the resampler's latency to the host. Keep the same local resource set
when reopening a project containing a resource-backed patch. Project state
stores the patch, and asset files are loaded separately. A patch requiring
missing resources is silent until you restore the resources or select a
supported preset.

## Platform scope

The desktop and MPC packages have separate host identities, installation
folders, and automation IDs. Both can load the original EDM programs with
compatible resources. DAW project chunks are specific to the VST3 wrapper.
TI2 playback is still approximate. The desktop wrapper uses one engine
instance per track and the host's generic UI.
