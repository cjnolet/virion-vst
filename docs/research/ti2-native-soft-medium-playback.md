# Native Soft and Medium playback

Soft2 and Medium3 now use the recovered56B80 graph and P506DE/P0B62 curve
interpolation through `PrimaryStream` and `PrimaryRuntime` in ordinary and
expanded Effects, for authored and imported patches. Their analytic transfers,
fitted gain rows and duplicate portable paths are deleted. Light1, Hard4 and
Wave Shaper6 remained approximate at this checkpoint. Subsequent
[Wave Shaper playback](ti2-native-wave-shaper-playback.md) leaves Light1 and Hard4.
Wider engine fallback removal is incomplete.

Both Soft/Medium neighborhoods contain all1026 certified immutable words.
The existing primary resource masks already distinguish these complete rows
from Light/Hard's unavailable outer256-word regions. The adapter never selects
Light/Hard or consumes their missing words. No clipping of lookup coordinates,
zero-filled replacement, fitted gain, buffering or additional latency is used.

The graph retains the original Treble/High Cut coefficient producers, filters,
cooldown, dry/wet gain ramps and64-frame controls. It uses the existing
normalized signed24 Engine/Character bus. The narrow qualified `LegacyPart`
receiver publishes the original selector/Drive/history fields: X34=200000,
Y34=400000+floor(unexpanded Drive coordinate/2), with the actual selector-reset
rule. Drive/Mix/Treble/High Cut carriers invert all128 panel bytes; matrix95/127
applies before Mix endpoint expansion. Quality and Tone add no invented work.
The pipeline is Filter Bank → Distortion → EQ → output high-pass → Patch Volume.

## Resources and lifetime

Generate the private bundle from the authenticated firmware:

```sh
python research/extract_distortion_primary_resource.py /private/path/TI.bin \
  --output /private/path/new-primary-resource
```

Keep `ti2-distortion-primary.bin` private. It contains the authenticated primary
and coefficient resources plus original unity/cooldown words. It does not
require a snapshot to fill a missing Soft/Medium cell. Both wrappers load this
Content filename; the CLI and MPC builder accept `--ti2-distortion-primary FILE`.
A48kHz Engine runs behind host SRC. Missing resources, incompatible research
profiles and unsupported Engine rates reject selection. Voice banks receive
the same immutable setup-time resource.

Within this family, selector changes construct fresh graph state at the next
vector boundary and apply the narrow original PART reset rule. Copy preserves
an in-progress vector; bypass/family exit/panic/reset clears the adapter.
Cross-family clocks remain independent. Complete original program-pool reuse,
supervisor scheduling, fades and shared control lifetime remain unqualified.

## Verification

The [scalar receipt](../validation/ti2-native-soft-medium-playback.json) separates
firmware comparisons, native integration, wrapper checks and full regressions.
Reference runs use matching FORCE_INTERPRETER/DEBUGGER=0 archives, genuine MMU
mapping, zero faults, empty stderr and no DEBUG notices. No fitted gain,
alignment or normalization is used.

The scoped original graph visits8192 vectors across Soft/Medium/null controls:
1048576 audio words and147456 graph-state words match exactly. The separate
16384-context primary1–4 prefix preserves its1324 explicitly unavailable audio
vectors; those omissions do not count as passing Light/Hard audio. The dense
Treble/High Cut producer cohort retains262140 fractional contexts.

Native stream checks cover2048 vectors and262144 exact output words and
histories. Runtime checks cover512 vectors, all128 carriers/matrix endpoints,
mid-vector edits, both Effects topologies, Engine guards/voice banks, actual
Desktop Content, reset/copy and zero processing allocations. Synthetic resources
exercise contracts; the same checks also run with the actual private bundle.
ASan/UBSan covers the integrated runtime,173 effect variants, all256 native
import bindings and2520 mix/control/rate/reset streams.

The actual MPC class wrapper checks Soft/Medium at44.1/48/96kHz hosts with a
48kHz Engine, MIDI audibility, selector-state restoration and zero processing
allocations. The isolated missing-resource control requires PATCH RESOURCE ERROR
and no substitute audio at48kHz. A separate frozen-baseline comparison confirms
36864 bit-exact stereo frames for the remaining Light/Hard/Wave Shaper algorithms
under O2/O3, including automation, reset and nonfinite handling; this makes no
claim about their TI2 fidelity.

The fresh combined `make -j4 all test` gate passes with249 compiler invocations.
A fresh actual SDK build with the standard compact profile passes all19 host
simulator checks with zero warnings/failures, restoring all2084 parameters and
re-saving an identical state chunk. An additional diagnostic host also reports
an identical chunk with no changed records or extra bytes. The first SDK run
had18 passes and one state-byte warning, followed by a metadata-filename error;
that intermittent warning remains retained and unlocalized. It is not erased
by the later successful checks. Final production/test hashes match both gates.

Full-preset sonic/listening acceptance, complete canonical streaming, ARM,
physical MPC and hardware CPU qualification remain separate work. All completed
owned workspaces are removed; original private input resources remain retained.
