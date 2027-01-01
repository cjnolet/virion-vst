# Virion experiment tools and DSP Lab

[FreqHeads DSP Lab](https://github.com/freqheads/dsp-lab) provides the shared
experiment infrastructure for the FreqHeads plugins. Its
[user guide](https://github.com/freqheads/dsp-lab/blob/main/docs/USAGE.md),
[build/install guide](https://github.com/freqheads/dsp-lab/blob/main/docs/BUILD_INSTALL.md),
and [developer guide](https://github.com/freqheads/dsp-lab/blob/main/docs/DEVELOPING.md)
explain the common tools and how to contribute.

## Install the experiment tools

Run these commands from this repository root:

```sh
python3 -m venv .venv
source .venv/bin/activate
python -m pip install -r requirements-dsp-lab.txt
python -m dsp_lab --version
```

Use `.venv\Scripts\Activate.ps1` to activate on Windows. Use this same Python
for tests and experiments. The requirements file pins a full DSP Lab commit;
updating shared `main` does not change a capture's selected implementation.
DSP Lab itself requires no C++ build. Native renderers still use this plugin's
own compiler/SDK instructions. Released MPC/DAW plugin installation does not
require DSP Lab.

The current pin includes the fixed-point filter transfer policy, wide
signed24 interpolation, retained-state non-restoring raw56 division and checked
bit-reversed address stepping used by the TI2 word processors and waveform FFT.
It also includes full DSP56300 R/N/M address composition, including actual
reverse-carry, single-correction and multiple-mask policies, at immutable commit
`a5805e7b7645f9d62a6ecd4030991bab52bf9edf`. The pin also provides
plain-RAM `LatestWriteJournal` transactions for the canonical voice graph
audio stage and `IndexedWriteJournal` lookup for the complete ordered
receiver/queue event stream. This revision retains the preceding journal
semantics alongside the maintained pure raw56
accumulator classification, explicit-status arithmetic and variable-shift
conditions required by the native shared-LFO frame. Complete copied status
words remain distinct from those pure conditions. These are build-time
header dependencies. The consumer still owns coefficient tables, topology,
control mappings and original state/cadence qualification. Installing an older
DSP Lab revision cannot build those processors; use the full pinned revision.

The current pin also provides the maintained `FixedEventClock` used by the
native X/Y ESAI clock, DAX and IRQ FIFO. The [audio-peripheral integration](research/ti2-native-audio-peripherals.md)
reuses these mechanisms without copying them into Virion. A fresh noneditable
remote install and exact old/new-header renderer comparison pass. Component
counter inputs, original CPU timing, whole-board execution and TI2 sonic parity
remain separate claims.

## Existing commands

```sh
python -m pip install -r comparison/requirements.txt
make all
python tests/comparison_test.py
python comparison/suite.py build/comparison
python comparison/compare.py reference.wav candidate.wav --output comparison.json
```

See the [comparison guide](../comparison/README.md) for the complete reference
setup, calibrated bank commands, and additional native resource arguments.
Host rendering additionally needs
`python -m pip install -r comparison/requirements-plugin-host.txt` and your own
reference installation/firmware.

`comparison/compare.py` and `comparison/host.py` are compatibility wrappers for
DSP Lab's original stereo PCM comparison and macOS message pumping. MIDI event
encoding, PCM24 output, file hashing, atomic reports, host loading, and bounded
bank execution are shared too. TI parameter mapping, SysEx/firmware protocols,
calibration, native resource setup, device startup, and research hypotheses
remain in Virion. The native-vs-reference metric still performs no fitted gain,
normalization, or automatic alignment. The original command's report schema is
preserved; new reference capture manifests also identify DSP Lab.

## Reproducibility and contributing

Keep generated audio local and record capture settings, input/reference/native
binary hashes, source commits, rate/block, reset, and latency behavior. Existing
archived experiments remain associated with their original source revisions.
Do not replace old evidence when upgrading the tooling.

Reusable host, I/O, signal/metric primitives, scheduling, provenance, or inspection improvements
belong in DSP Lab. Plugin DSP, parameter semantics, and acceptance criteria
belong here. Validate a shared change, publish its commit, then update
`requirements-dsp-lab.txt` and run the affected tests. The DSP Lab developer
guide describes this process.

## Firmware and C++ reuse

The research tools use DSP Lab 1.1's generic chunk/record readers, stored-word
formats, sign extension and sparse-memory writes. Virion keeps its model
selection, slot layouts, memory routing, parameter descriptors and tests. See
[the research setup](../research/README.md) and DSP Lab's
[API reference](https://github.com/freqheads/dsp-lab/blob/main/docs/API.md),
[backend contract](https://github.com/freqheads/dsp-lab/blob/main/docs/FIRMWARE.md),
and [C++ API](https://github.com/freqheads/dsp-lab/blob/main/docs/CPP.md).

## Repository script paths

Developer commands and helper sources live in `scripts/` (formerly `tools/`).
Use the updated paths in the current build, tests and guides. Historical
experiment reports and frozen source snapshots retain their acquisition-time
paths; reproduce those snapshots at their recorded revision. External SDK
checkouts keep their own directory layout.

Skin generators, preview support, editable artwork and bundled fonts are grouped
under [`mpc-skin/`](../mpc-skin/README.md). SDK-required project inputs and
generated package skin folders retain their native layout.

## Reusable runtime DSP

See [runtime integration](RUNTIME_DSP.md) for shared blocks, per-plugin settings, build dependencies and the exact-output regression command. Prefer parameterized shared mechanisms before adding local copies. Sound-specific design and acceptance remain in this plugin.
