# Native modern Rate and Bit Reducer playback

Selectors18/19 use the recovered56BD5 graph through ModernStream and
ModernRuntime in ordinary and expanded Effects, for authored and imported
patches. The old reducer arithmetic, fitted bus scale, first-signal clock rule,
zero-Drive shortcut and duplicate portable transfers are deleted for these two
selectors. Engine-wide fallback removal remains incomplete.

The adapter uses the existing normalized signed24 Engine high-pass/Character
boundary. It does not introduce buffering, sample latency or a fitted gain.
Filter Bank precedes Distortion, then EQ, output high-pass and Patch Volume.
The original Mix graph is visited even at Mix0. The actual drive cooldown owns
wet admission; software bypass disables the owner.

Drive and Mix display carriers invert to the original coordinates, with matrix
offsets95/127 applied before original endpoint expansion. Mix and lossless TI
Quality expand the positive endpoint; Drive does not. All128 byte values are
covered. Quality uses the retained original byte when available and original
default127 for authored states without that metadata. The separate portable
1..4 oversampling selector is not reinterpreted as TI Quality. Tone, Treble and
High Cut do not invent processing absent from56BD5.

Controls are fixed for each64-frame vector. Rate Reducer preserves the wide
phase accumulator within that vector and transfers it at the original vector
boundary. Per-sample phase limiting changes the algorithm. The stream keeps
dry/wet gain ramps, held/interpolated samples and cooldown histories, with
per-sample rollback on rejection and no processing allocations.

## Private resources and admission

Extract the static coefficient tables and standard modern MAIN globals locally:

```sh
python research/extract_distortion_rate_resource.py /private/path/TI.bin \
  --output /private/path/new-modern-reducer-resource
```

Keep `ti2-distortion-rate.bin` private. Both wrappers load it from Content;
the render CLI and MPC builder accept `--ti2-distortion-rate FILE`. A48kHz
Engine is required behind host-rate conversion. Missing tables, unsupported
Engine rates and incompatible research profiles reject selection rather than
selecting another transfer. Voice banks receive the same resource binding.

The extractor authenticates MAIN56533's descriptor5B8A5 and executable copy
body5B8AB. That body copies56521 to X1FA8. The loader's initial X1FA8 value is
not the executing modern MAIN value. Other globals are actual original words;
no rate/countdown timing rule is inferred from a nominal sample rate.

Selector changes construct fresh histories at the next vector boundary.
Leaving the family, software bypass, panic and reset clear the owner; copies
retain an in-progress stream. These are explicit adapter policies, not proof
of TI2 program-pool reuse, graph fades or complete supervisor/event ownership.

## Qualification and limits

The [scalar receipt](../validation/ti2-native-modern-reducer-playback.json)
separates original instruction comparisons, synthetic contracts, actual-resource
runtime tests, broader native regression and the actual MPC class wrapper.
Original comparisons use matching FORCE_INTERPRETER/DEBUGGER=0 archives,
genuine MMU mapping, no DEBUG-mode execution, zero faults and zero word error.
There is no fitted gain, phase or delay.

The original RNG prefix is retained. A separate2048-vector modern MAIN cohort
adds the real copy producer and48kHz controls to the original6144-vector graph
cohort. Native stream/vector checks cover4096 additional vectors, including
wide phase behavior, Mix thresholds, cooldown, copy/reset/retry and allocation
checks. Actual-resource runtime checks cover controls and matrix endpoints,
mid-vector edits, selector changes, both Effects topologies, Engine guards,
voice-bank resources and desktop Content.

MPC checks use both selectors, note60/velocity100,128-frame blocks, state
restoration and44.1/48/96kHz host rates with a48kHz Engine. The missing-resource
control is isolated at48kHz and requires PATCH RESOURCE ERROR with no substitute
audio. A separate fresh native SDK build with the standard compact profile and
private resources passes19 host_sim checks with zero warnings/failures. It
produces sound from the default factory program, tests32/128/512-frame blocks,
restores all2084 published parameters and re-saves an identical state chunk.
That ABI/state smoke is separate from the selected-reducer audio cohort and
does not establish ARM, device, CPU or full-preset/listening acceptance.

Failed attempts are retained. The synthetic fixture originally used a sentinel
rate word that delayed the first latch through the Cabinet audibility probe;
the fixture now uses the observed48kHz coordinate, with the original audibility
assertion preserved. An obsolete reset test called LegacyDistortion after its
selector had been removed; it now exercises the actual native reducer owner.
The earlier copy-producer driver entered a descriptor and is superseded by
the corrected executable-body qualification. These are separate failures;
none establishes a reason to change the recovered DSP or relax thresholds.

The first SDK smoke used the raw internal UI projection and partial Content;
it failed state checks and rendered silence. Standard compact preparation then
stopped at a missing Character resource. Recreating the complete Character
bundle from authenticated firmware/fixed banks produces the exact previously
qualified bytes. With that dependency present, normal preparation and the
fresh SDK host pass. Both failed attempts remain in the receipt.

Other distortion families, source/control/filter/effect substitutions, full
canonical streaming activation and whole-engine TI2 fidelity remain open.
