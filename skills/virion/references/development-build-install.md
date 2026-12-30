# Development, build and install

## Prepare the right checkout and dependencies

Use `include/virion/` for shared native DSP, schema, and import changes,
`desktop/` for the VST3 wrapper, and `mpc/Virion/src/` for the MPC adapter.
Check the affected wrappers when changing shared behavior. Preserve unrelated
work in the checkout.

Read the DSP Lab skill before changing reusable infrastructure. Install the
repository's pin from `requirements-dsp-lab.txt` into the interpreter used
for the build and tests.

For MPC work, locate the MPC Plugin Builder SDK by its `framework/mpc_plugin.h`
and `tools/build.py`. Read the applicable build, test, packaging, or deploy
skills in the SDK's `.agents/skills/` directory.

## Build and check the shared engine

From Virion root, the Makefile defines:

```sh
make all test
make comparison-test
make comparison-suite
```

`comparison-suite` writes local fixtures. Use the same configured Python environment for required analysis/MIDI packages; `comparison/requirements.txt` defines legacy comparison dependencies. C++ code targets C++17 with warnings treated as errors. On macOS where libc++ discovery fails, use the compiler/SDK include setup documented in `comparison/README.md`, not a guessed compiler downgrade.

Run checks appropriate to the change: DSP audible/lifecycle/allocation tests for audio behavior, importer/preset compatibility for schema changes, and sanitizers for memory/undefined-behavior concerns. Existing evidence does not replace tests of the final combined code. New Patch/FX fields need semantic `samePatch` equality/mutation coverage, serialization, and native MPC snapshot bindings; preserve stable parameter IDs/order and append fields through `scripts/configure_mpc.py`. Keep noneditable native metadata in snapshots as well as editable controls. Do not copy another branch's complete Engine/Patch over local changes.

## Build and validate Desktop VST3

Follow `docs/build.md#desktop-vst3` for the current CMake, Steinberg VST3 SDK,
and pinned DSP Lab setup. Configure from `desktop/`. On macOS the documented
build produces `build/desktop/VST3/Release/Virion.vst3` for Apple Silicon and
Intel. Use an explicit `VIRION_CONTENT_DIR` only when packaging local TI2
resources.

Run CTest for Steinberg's validator and use `desktop/tests/test_host.py` for
MIDI, automation, and state recall checks on the actual bundle. Add `--edm`
when testing a bundle with the complete local EDM resource set. Desktop
validation covers the tested host and build architecture. Check the MPC
wrapper or hardware separately when the task depends on it.

When installation is authorized, copy the whole bundle to the selected VST3
folder. The macOS user location is `~/Library/Audio/Plug-Ins/VST3/`. Rescan
from the DAW and use `desktop/README.md#install-and-play` for playback and
resource troubleshooting. Building and running the validator leave installed
plugins alone.

## Build MPC artifacts

Use Virion's wrapper rather than a guessed SDK project path. The following commands and flags are defined by `scripts/build_mpc.py`; substitute the current interpreter and SDK path:

```sh
python scripts/build_mpc.py --sdk /path/to/mpc-plugin-builder-sdk --target native
python scripts/build_mpc.py --sdk /path/to/mpc-plugin-builder-sdk \
  --target all --package --ti2-filters /path/to/ti2-filter-v8.tables
```

The build interpreter needs Pillow. The SDK needs its compiler/toolchain; first-run downloads may require network permission. `--package` requires `--target all`. The wrapper regenerates schema and skins, compiles native and requested ARM libraries, runs adapter/resource/rate/visual/skin and host tests, and writes `build/mpc-validation.txt`. Coordinate before regeneration during shared UI work.

Supply the selected private resource cohort explicitly when required, using `--ti2-oscillators /path/tables --ti2-waves /path/waves` together and the envelope/filter/arp flags listed in the usage reference. Record hashes of source files and packaged Content: the wrapper can copy existing legacy private filter/effect resources, so “build succeeded” does not prove the intended cohort was used. Keep private extracted resources, firmware-derived waveform atlases, snapshots and reference audio uncommitted; generated plugin skin assets follow the repository's normal policy. Inspect package contents and filenames rather than assuming the most recently named ZIP contains the new binary/skin.

Outputs are under `mpc/Virion/build/` and `mpc/Virion/dist/`. Verify native plus both ARM libraries for a release package, all expected resources, parameter restoration and generated skin assets. For focused host investigation, the SDK skill defines:

```sh
/path/to/sdk/.sdk-tools/host_sim /path/to/native/plugin.dylib dump
/path/to/sdk/.sdk-tools/host_sim /path/to/native/plugin.dylib test --seconds 3 --wav /path/to/new-output.wav
```

Use `.so`/`.dll` and `host_sim.exe` where appropriate. Investigate failures and explain unresolved warnings. Do not treat host-state byte differences, semantic patch equality and audio equality as interchangeable checks.

## Install on MPC only within authorization

After a reviewable, validated package exists, check whether the current conversation already explicitly authorizes this install/update, device and destination. If not, ask before mutating a drive/device. Reuse authorization within its actual scope; a previous build or unrelated install is not authorization. Manual folder installation does not require SSH or firmware modifications.

For network deployment use the SDK's supported tool only after the deployment skill and user authorization establish the current address/drive. Its verified noninteractive form is:

```sh
python /path/to/sdk/tools/mpc_remote.py <current-ip> update /path/to/virion/mpc/Virion --drive <chosen-drive> --yes --no-color
```

Use `add` for a first install. Follow current `--help` and deployment documentation for discovery, staging and verification. Never embed remembered IPs, credentials or removable-drive paths in reusable scripts. Keep changes inside the requested plugin destination.

An MPC application restart can lose an unsaved project. Remind the user to save and obtain separate explicit restart consent unless already given; installation consent alone does not cover it. Explain that MPC rescans plugins at startup and hardware verification remains a separate outcome. Do not restart, eject storage, deploy or publish simply because validation passed.
