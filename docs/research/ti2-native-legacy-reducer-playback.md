# Native old reducer/filter playback

Old Bit Reducer, Old Rate Reducer, Low Pass and High Pass (selectors8–11) now
run the recovered56BD5 graph through `distortion_rate_word::LegacyStream` and
`LegacyRuntime` in ordinary and expanded Effects, for authored and imported
patches. Their legacy quantizer, fitted input scale, measured clock/filter
approximations and duplicate portable processors are deleted. Digital5/Rectifier7
have their [subsequent native qualification](ti2-native-digital-rectifier-playback.md).
Distortion1–4/6 and wider engine substitutions remain; the overall fallback-removal
target is not complete.

The stream preserves original dry/wet ramps, quantization, one-sample-old rate
output, wide phase within each64-frame vector, and the actual shared PART
X35/Y35/X36/Y36 histories. Per-sample phase limiting would change the rate
algorithm. It uses the existing normalized signed24 Engine/Character boundary,
with no fitted gain, buffering, added latency or processing allocation. The
chain is Filter Bank → Distortion → EQ → output high-pass → Patch Volume.

`LegacyPart` publishes the narrow selector/gain/Drive/history side effects of
50751/504B8 and50766. Legacy selection sets X34 to200000, clears histories
only when the actual legacy selection changes and preserves Y34. Modern
selectors return without changing these legacy fields. Drive stores
`400000 + floor(coordinate/2)` in Y34; its coordinate is unexpanded. This is
not a replacement for the complete receiver's program selection/rebuild or
unrelated mixer coefficient side effects.

All128 Drive/Mix carriers invert exactly. Matrix95/127 offsets apply in the
original coordinate domain before Mix endpoint expansion. Tone, Treble,
High Cut and Quality do not invent processing absent from the selected graph.
Mix0 still visits its original ramps and word transfers.

## Private resources

The running48kHz rate globals differ from the loader image. A fresh read-only
two-DSP capture, qualified against untouched golden PCM, observes X484B5=3E8000
and X484B7=FF96E4 (signed−26908) on both DSPs. The loader's400000/0 pair is not
the ordinary48kHz context. The observer is audio-neutral for its declared
calibration cohort; it is not an exact-instruction timestamp.

Bundle those qualified globals with authenticated static coefficient tables:

```sh
python research/extract_distortion_legacy_rate_resource.py /private/path/TI.bin \
  --context /private/path/qualified-probe/protocol.json \
  --output /private/path/new-legacy-reducer-resource
```

The context must be a completed golden-qualified48kHz
`comparison/distortion_globals_probe.py --calibration-only` receipt, with both
DSPs present, zero faults and identical declared globals. No missing memory
is filled. Keep `ti2-distortion-legacy-rate.bin` private. Both wrappers load
that Content filename; the CLI and MPC builder accept
`--ti2-distortion-legacy-rate FILE`. They run a48kHz Engine behind host SRC.
Missing tables, incompatible research profiles and unsupported Engine rates
reject selection. Voice banks receive the same immutable setup-time binding.

Controls change at vector boundaries. A selector change constructs fresh graph
gains and applies the original PART history reset rule. Bypass, family exit,
panic and reset clear this adapter; copying retains an in-progress vector.
Cross-family changes start an independent local clock. Original complete
program-pool reuse, fades and supervisor/event lifetime remain unqualified.

## Verification

The [scalar receipt](../validation/ti2-native-legacy-reducer-playback.json)
separates original instruction, actual-resource, synthetic, native regression
and wrapper scopes. Strict original comparisons use matching
FORCE_INTERPRETER/DEBUGGER=0 archives, genuine MMU mapping, zero faults, empty
stderr and no DEBUG-mode notices. No gain, phase or delay fitting is used.

The original RNG prefix is unchanged. A separate4096-vector cohort adds
actual48kHz globals and byte controls:524288 original graph output words and
32768 graph-state words match exactly in optimized and UBSan builds. Across
the retained and appended cohorts,8192 native stream vectors match1048576
output words and65536 state words. The original56C52 inner cohort separately
checks4096 contexts. A4096-context no-program receiver cohort checks32768
selector/gain/Drive/history words; it excludes the complete rebuild/supervisor.

Native stream contracts cover4096 vectors,524288 output words, shared PART
publication, copy/reset/retry, invalid inputs and zero allocations. Runtime
contracts cover1024 vectors, exact controls/matrix endpoints, mid-vector
edits, both Effects topologies, Engine guards/voice banks, actual Desktop
Content and no processing allocations. Synthetic fixtures prove plumbing;
actual private resources provide a separate cohort.

The actual MPC class wrapper checks all four selectors with note60/velocity100,
128-frame blocks, state restoration and44.1/48/96kHz host rates with a48kHz
Engine. The missing-resource control at48kHz requires PATCH RESOURCE ERROR
and no substitute audio.

A fresh actual native SDK build with the standard compact profile and complete
local resource cohort passes all19 `host_sim` checks, with zero warnings or
failures. The default factory program is audible;32/128/512-frame blocks,
all2084 restored parameters and a byte-identical re-saved state pass. This
ABI/state smoke is separate from the four-mode class-wrapper audio cohort and
does not establish device or CPU acceptance. Its workspace has been removed.

The final combined gate, including Digital/Rectifier, passes247 compiler
invocations under `make -j4 all test`, followed by a fresh19-check SDK host
pass. Its final snapshot and scalar evidence are in the
[Digital/Rectifier receipt](../validation/ti2-native-digital-rectifier-playback.json).
The initial full runs exposed the missing EQ fixture binding and an obsolete
static-EQ/research order expectation. Both failures are retained; the corrected
checks preserve audibility and compare the independent native stage composition.

The old half-Mix test assumed the approximate processor's immediate selector
change and unquantized gain. It now compares the exact native graph with both
owners reset to the same vector boundary. The first integration attempt had
left the preceding filter's vector in progress and failed; that result is
retained. Independent mid-vector tests preserve the64-frame policy. Cabinet
audibility, DC/channel isolation and173 variant checks remain passing.

Full-preset sonic/listening acceptance, complete canonical streaming, ARM,
physical MPC and hardware CPU qualification remain separate work. Firmware,
tables, snapshots and audio remain private; owned test workspaces are removed.
