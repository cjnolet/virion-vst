# Native Digital and Rectifier playback

Digital5 and Rectifier7 now use the recovered56B80 graph through
`LegacyCommonStream` and `LegacyCommonRuntime` in ordinary and expanded
Effects, for authored and imported patches. Their fitted input/gain curves,
approximate Rectifier/DC-blocker and duplicate portable transfers are deleted.
At this checkpoint Light/Soft/Medium/Hard1–4 and Wave Shaper6 remained in
LegacyDistortion. Subsequent [Soft/Medium playback](ti2-native-soft-medium-playback.md)
leaves only Light1, Hard4 and Wave Shaper6;
wider engine substitutes remain. Complete fallback removal is not established.

The stream preserves Digital's separately limited multiply/shift stages,
Rectifier's asymmetric transfer and original high-pass histories, Treble and
High Cut producers/filters/cooldown, dry/wet ramps and64-frame controls. It
uses the existing normalized signed24 Engine/Character bus, without a fitted
gain, buffering, added latency or processing allocations. The pipeline is
Filter Bank → Distortion → EQ → output high-pass → Patch Volume, including
flat EQ, Drive0 and Mix0.

The shared narrow `LegacyPart` publishes the separately qualified50751/504B8
selector/gain/history and50766 Drive fields. Its full program/rebuild and
unrelated mixer side effects remain external. Drive is unexpanded and maps
to `Y34 = 400000 + floor(coordinate/2)`; X34 is200000 after legacy selection.
Drive/Mix/Treble/High Cut display carriers invert all128 original bytes.
Matrix95/127 offsets apply before the original Mix endpoint expansion.
Tone and Quality do not invent processing absent from the graph.

## Resources and ownership

Bundle the authenticated static tables with a qualified live48kHz context:

```sh
python research/extract_distortion_legacy_common_resource.py /private/path/TI.bin \
  --context /private/path/qualified-probe/protocol.json \
  --output /private/path/new-digital-rectifier-resource
```

The context has the same strict requirements as the
[old reducer/filter bundle](ti2-native-legacy-reducer-playback.md): completed
golden-qualified PCM-neutral observation, two DSPs, zero faults and an actual
48kHz control coordinate. The rate offset is the observed signed−26908,
not the loader's zero. The original cooldown reload comes from the loader's
actual X1FA7 word; no nominal-rate timing rule is inferred.

Keep `ti2-distortion-legacy-common.bin` private. It contains the static common
tables, the nine-word Drive table and filter/control globals. It does not
supply primary curves or a mutable Wave Shaper epoch. Those primary/wave
words remain unavailable and cannot be selected by this stream; unused zero
storage is never consumed as an implementation of another selector.

Both wrappers load that Content filename. The CLI and MPC builder accept
`--ti2-distortion-legacy-common FILE`. A48kHz Engine is required behind host
SRC. Missing data, incompatible research profiles and unsupported Engine rates
reject selection. Voice banks receive the same immutable setup-time resource.

A selector change constructs fresh graph histories at the next vector boundary
and applies the original narrow PART reset rule. Copies retain an in-progress
vector; bypass, family exit, panic and reset clear the adapter. Cross-family
clocks are independent. Full original program-pool reuse, graph fades and
supervisor/event lifetime remain unqualified.

## Verification

The [scalar receipt](../validation/ti2-native-digital-rectifier-playback.json)
keeps original, native, synthetic, wrapper and combined-regression scopes
separate. Original instruction runs use matching FORCE_INTERPRETER/DEBUGGER=0
archives, genuine MMU mapping, zero faults, empty stderr and no DEBUG notices.
No gain, delay or phase fitting is used.

The scoped Digital/Rectifier cohort visits8192 vectors per selector,16384
total:2097152 graph audio words,360448 graph-state words and65536 producer
words match exactly in optimized and UBSan builds. The existing additional
common-transfer32768-context prefix is retained separately. This scoped recipe
does not claim the broad live-wave cohort or consume unavailable Wave Shaper
data. The new stream matches the independently instruction-qualified vector
graph's audio and every retained history.

Native stream contracts cover2048 vectors and262144 output words, actual PART
histories, copy/reset/retry, invalid inputs and allocation checks. Runtime
contracts cover512 vectors, all128 carriers/matrix endpoints, mid-vector
edits, both Effects topologies, Engine guards/voice banks and actual Desktop
Content. ASan/UBSan covers synthetic and actual private resources, plus EQ
integration. Synthetic fixtures establish plumbing, not TI2 fidelity.

The Rectifier/Triangle Fold order check preserves98304 exact stereo frame
comparisons over active/flat EQ, Drive0/66/127 and partial/full Mix. The removed
Rectifier approximation had a distinct empirical flat-EQ route; the native
graph always completes EQ before the output high-pass. That intended change
is explicit rather than hidden by a gain adjustment. The static Old Rate
Reducer order check likewise now composes an independent native reducer, EQ
and high-pass, including neutral/modulated assignments and research rejection.

The173 effect variants, all256 import bindings and2520 mix/control/rate/reset
streams pass. The actual MPC class wrapper checks Digital/Rectifier and the
previous old reducer/filter family separately at44.1/48/96kHz hosts, with a
48kHz Engine, MIDI audibility, state restoration and zero processing allocations.
Missing-resource controls at48kHz require PATCH RESOURCE ERROR and no substitute
audio. All completed owned workspaces are removed; private input resources
remain retained for reproducible regression.

The final combined `make -j4 all test` gate passes with247 compiler invocations,
including the previous old reducer/filter family and native12–25 regressions.
A fresh actual native SDK build with standard compact-profile preparation
passes all19 `host_sim` checks with zero warnings/failures: default-factory
MIDI audibility,32/128/512-frame blocks, all2084 parameters restored and an
identical re-saved state chunk. This ABI/state smoke is separate from the
selected-mode audio cohorts. All final production/test inputs match the
validated snapshots; the next primary-stream prototype is excluded.

Full-preset sonic/listening acceptance, complete canonical streaming, ARM,
physical MPC and hardware CPU qualification remain separate work.
