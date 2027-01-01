# Native Wave Shaper playback

Wave Shaper6 now runs the original56B80 graph and50297 wrapped-table transfer
through `WaveShaperStream` and `WaveShaperRuntime`, in ordinary and expanded
Effects for authored and imported patches. Its fitted0.30545 bus scale,
approximate High Cut filter, legacy transfer and duplicate portable sine/tanh
paths are deleted. Only Light1 and Hard4 remain in LegacyDistortion. Wider
engine fallback removal remains incomplete.

The stream retains the signed24 pre-drive transfer, wrapped multiplication by64,
original signed interpolation coordinate and gain transfer, Treble/High Cut
coefficient producers, filters/cooldown, Mix ramps and64-frame controls. The
pipeline is Filter Bank → Distortion → EQ → output high-pass → Patch Volume,
including Mix0. There is no fitted gain, buffering, added latency or processing
allocation. Quality and Tone add no processing absent from the original graph.

## Existing resource owners

The ordinary adapter binds the same decoded `FilterTables` sine atlas, Drive
and shaper gain used by native voice processing. The existing
`ti2-distortion-primary.bin` supplies graph coefficient controls, unity and
cooldown. It does not supply the Wave Shaper transfer data or certify new primary
curve neighbors. Filter resources version5 or later contain the required shaper;
the complete EDM cohort uses version8.

Only the129 reachable cells40082..40102 enter the Wave adapter. The entire
signed24 pre-transfer domain is checked: original signed wrapping always places
both interpolation neighbors inside that existing sine neighborhood. Wider wave
RAM remains unavailable. The [read-only observation](ti2-remaining-distortion-memory.md)
checks that the decoded owner equals authenticated loader values and both live
DSPs across all18 declared controls and calibration. It does not certify every
physical memory epoch as immutable.

Each resource binding copies a single setup-time decoded atlas epoch. Changing
that owner rebinds and resets the Wave graph; the adapter does not invent an
independent waveform or retain a stale borrowed pointer. The existing parent
resource and48kHz Engine lifecycle applies, including voice-bank propagation.
Full canonical OS/resource scheduling and mutations outside that decoded owner
remain separate work.

Both wrappers already load `ti2-filter.tables` and `ti2-distortion-primary.bin`.
Supply both resources; no additional private Wave bundle is introduced. The CLI
and MPC builder use their existing `--ti2-filters FILE` and
`--ti2-distortion-primary FILE` options. Both wrappers run the48kHz engine behind
host SRC. Missing either resource, unsupported Engine rates and incompatible
research profiles reject Wave selection, including Mix0.

The narrow qualified `LegacyPart` publishes the original selector/Drive/history
fields. Graph controls update at the next vector boundary. Bypass/family exit,
panic and reset clear the stream; copies retain an in-progress vector. Complete
original program-pool reuse, graph fades, cross-family clock ownership and
supervisor lifetime are not established by this adapter.

## Verification

The [scalar receipt](../validation/ti2-native-wave-shaper-playback.json) separates
firmware comparisons, native contracts, resource-owner observations, wrapper
checks and combined regressions. No gain, delay, phase fitting or normalization
is used. Original instruction checks use matching FORCE_INTERPRETER/DEBUGGER=0
archives, genuine MMU mapping, zero faults, empty stderr and no DEBUG notices.

Optimized and UBSan firmware comparisons each pass8192 Wave vectors:1048576
audio words,180224 graph-state words and32768 coefficient-producer words match
exactly. The existing32768-context additional common-transfer prefix remains
separate, with2097152 audio and65536 control words checked. No unavailable
Wave cell is consumed.

Stream contracts cover2048 retained vectors and262144 output words/histories,
plus all16777216 signed24 pre-transfer coordinates, invalid-input retry,
copy/reset and allocation checks. Runtime contracts cover256 vectors, all128
control carriers/matrix endpoints, mid-vector edits, both resource-load orders,
both Effects topologies, Engine guards/voice banks and actual Desktop Content.
Synthetic fixtures exercise contracts; actual decoded owners are checked
separately. The High Cut test now compares original native graph histories at
20/21/20480Hz rather than asserting the removed approximation's dead zone and
fitted attenuation. Its positive response/tail, reset and EQ-order checks remain.

ASan/UBSan passes the integrated runtime,173 effect variants, all256 import
bindings and2520 mix/control/rate/reset streams. The5/7 sample regression passes
2048 vectors. Remaining Light/Hard output stays bit-exact against the frozen
pre-Wave source for32768 stereo frames under O2/O3 across four rates, including
automation, reset, nonfinite containment and signed zero; this is compatibility,
not a TI2-fidelity claim for those approximations.

The actual MPC class wrapper passes44.1/48/96kHz host rates with a48kHz Engine,
MIDI audibility, selected-state restoration and zero processing allocations.
The48kHz missing-resource controls separately remove the atlas, graph controls,
and both files; each requires PATCH RESOURCE ERROR and no substitute audio.

The combined fresh `make -j4 all test` gate passes with251 compiler invocations.
A fresh native SDK build using the standard compact profile passes all19
checks with zero warnings/failures, restoring all2084 parameters and re-saving
an identical state chunk. Five further diagnostic host runs also pass19 checks
each with identical chunks and no changed state records or extra bytes. The
earlier Soft/Medium SDK byte warning remains retained and unlocalized; these
successes do not erase it. Runtime/test hashes match both final gate snapshots.

Full-preset sonic/listening acceptance, complete canonical streaming, a complete
VST3 bundle, ARM, physical MPC and hardware CPU qualification remain separate.
All completed owned workspaces are removed; private source resources and the
required regression observations remain local.
