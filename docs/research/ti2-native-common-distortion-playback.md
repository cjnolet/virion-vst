# Native Wide, Bounce and Fold playback

Selectors12..17 now execute the recovered common56B80 graph in ordinary and
expanded Effects, for authored and imported patches. Wide, Soft Bounce and
Triangle Fold approximations have been deleted from LegacyDistortion. Hard
Bounce, Sine Fold and Sawtooth Fold no longer reach generic tanh. This is a
six-selector replacement; **engine-wide fallback removal remains incomplete**.

The duplicate selector12..17 transfers in ExtendedEffects are deleted too.
Its standalone portable distortion helper returns an unavailable result for
these enabled selectors, including Mix0; Effects supplies CommonRuntime before
that helper. Explicit software bypass and an externally owned insert remain
separate successful operations.

CommonRuntime uses the [qualified stream](ti2-native-common-distortion-stream.md):
original dry/wet gain ramps, treble/high-cut filters, transfers, countdowns and
Wide's separate gate. It uses the existing normalized signed24 bus shared with
the Engine high-pass and native Character, without the old `.30545` calibration
or another fitted gain. It adds no sample buffering or latency. Remaining
source/voice and whole-chain levels are not established by this bus contract.

Drive/Mix/Treble/HighCut display carriers invert to exact original coordinates
for all128 byte values. Drive and Mix matrix offsets enter that coordinate
domain; only Mix expands its positive endpoint. Generic per-sample smoothing
does not feed the native processor. It samples controls at a continuous64-frame
boundary. Quality/Tone are not invented as inputs to a graph that ignores them.

Both orchestration paths place Filter Bank before Distortion, then EQ and the
output high-pass. Patch Volume follows the insert through the existing Engine
bus. Other selected algorithms keep their separate fidelity limits.

## Original global owner

The loader's X1FA8 is not modern MAIN's executing value. A calibrated read-only
capture observed different active/idle DSP values while default/observed PCM
remained exactly equal to the untouched reference. The template56533 copies
its source56521 to X1FA8 through descriptor5B8A5, whose executable body starts
at5B8AB. The playback oracle executes that body before checking the graph with
its resulting control context.

The initial527d2791 reference driver incorrectly entered the descriptor itself.
It reached the copy body after interpreting descriptor words and logging a
DEBUG opcode. Its copy-producer qualification is superseded by the corrected
body-entry cohort in the scalar receipt; native/wrapper contracts are separate.
The corrected gate rejects DEBUG-mode execution as well as emulator faults.

The private resource authenticates the control/transfer tables and standard
modern MAIN globals. Countdown reload is the actual original word, also
observed after48kHz startup; no seconds-to-rate rule is guessed. Mutable Wave
Shaper cells stay absent. These selectors only consume static folding data.

## Setup and lifetime

Extract locally with the pinned build Python:

```sh
python research/extract_distortion_common_resource.py /private/path/TI.bin \
  --output /private/path/new-common-resource
```

Keep the generated `ti2-distortion-common.bin` private. Supply it to the CLI or
MPC builder using `--ti2-distortion-common FILE`, or put it in desktop Content.
Both wrappers recognize it and use a48kHz Engine behind host-rate conversion.
No firmware interpreter is linked into production.

Engine admission rejects selected, enabled modes without their tables, at an
unsupported Engine rate or in an unsupported effect profile. Resources are
copied during setup and propagated to voice banks. Rendering performs no I/O or
allocation. Software bypass disables the owner; Mix0 still visits its original
gain/filter/history graph. Missing resources never select the old processor.

Selector changes construct fresh histories at the next vector boundary.
Leaving the family, software bypass, panic and reset clear its owner. Copies
retain an in-progress stream. These explicit adapter policies do not establish
TI2 program-pool reuse, old/new graph fades or supervisor/event lifetime.

## Evidence and limits

The [scalar receipt](../validation/ti2-native-common-distortion-playback.json)
separates original comparisons, native contracts, broader regression checks
and MPC checks. Original qualification requires genuine MMU mapping and
matching FORCE_INTERPRETER/DEBUGGER=0 archives. Word comparisons fit neither
gain, phase nor delay. Synthetic fixtures establish contracts; private original
resources supply the fidelity cohort.

Native checks cover controls/matrix endpoints, mid-vector edits, reset/copy,
ordinary/expanded ordering, admission, bank copies, desktop Content and no
processing allocations. MPC positive checks use all six selectors, note60,
velocity100,128-frame blocks and state restoration at44.1/48/96kHz host rates.
The missing-file control isolates48kHz and checks the formatted resource error
and absence of substitute audio. The UI status carrier is a0..1 indicator,
not the internal error enum.

Failed/incomplete attempts remain private, including missing wrapper
prerequisites and the incorrect status-enum assertion. DSP Lab owns disposable
workspaces, which are removed after each run. No complete-preset, device, ARM
performance or fallback-free-engine claim follows from this qualification.
Other distortion families and wider source/control/filter/effect work remain.
