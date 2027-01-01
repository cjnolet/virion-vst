# Native Light distortion playback

Light1 uses the native P56B80/P506DE graph, sample stream and ordinary Effects
adapter alongside Soft2 and Medium3. The analytic Light curve, fitted gain/delay
and portable tanh implementation are removed. Hard4 remains approximate, and
the wider ordinary source/voice/effects scheduler still needs integration.
This change does not complete engine-wide fallback removal.

## Lookup ownership and resources

The complete Light neighborhood4535B..4575C comes from the existing native
startup owner. Its explicit fresh OsTIrus MMU allocation, ordered loader,
heap/control leaves, code/compiler bootstrap and voice-template stages agree
with calibration and18 independently qualified live cases on both DSPs.
All263340 comparisons are exact. The34 loader-absent words have an identified
allocation owner; the extractor does not replace missing reads with zeroes.
This is the declared fresh OsTIrus allocation contract, not a universal claim
about uninitialized physical TI hardware RAM.

The optional v2 `ti2-distortion-primary.bin` carries that complete Light row
alongside the unchanged Soft/Medium data and graph controls. Its declared first
selector is1. The loader-only v1 format still starts at2 and remains valid for
Soft/Medium and Wave Shaper graph controls. Relabeling incomplete v1 data as v2
is rejected. Hard's unavailable cells remain masked in both versions.

Build v2 privately from the authenticated local firmware and qualified observer
protocol using the pinned DSP Lab environment:

```sh
python research/extract_distortion_primary_resource.py /private/TI.bin \
  --include-light --context /private/qualified-observation/protocol.json \
  --output /private/fresh-primary-resource
```

Use the existing CLI/build option `--ti2-distortion-primary FILE`. Both wrappers
already load this filename; wet Light requires v2 and the48kHz native adapter.
Desktop complete-content readiness requires Light support. Missing data or a
valid older v1 file rejects wet Light with PATCH RESOURCE ERROR. No replacement
transfer, fitted gain or resource snapshot is used when the file is absent.

## Exact dry endpoint

Existing default settings select Light at Mix0, including during construction
of resource-free Engines at44.1kHz. Those defaults and saved presets remain
unchanged. The native stream can eliminate the wet branch only in a fresh or
already eliminated epoch whose effective Mix remains zero. It still executes
the original dry/wet gain nodes, sentinel initialization, signed24 input
conversion and output transfer. The unbound curve resource contains no known
lookup cells, and the eliminated branch never reads it.

An independent original graph retains all wet processing across8192 dry
vectors with varied Light/Soft/Medium selectors, Drive, Treble, High Cut,
coefficients and signed24 inputs. Its1048576 audio words equal the eliminated
native stream exactly. Wet filter histories intentionally differ: the eliminated
epoch cannot become wet. A positive Mix or Mix modulation rejects atomically
until actual usable resources are bound, which resets that epoch. Possible
matrix/LFO Distortion Mix receivers require usable tables even at zero base
depth. A previously processed real wet state cannot switch to elimination.
This optimization adds no approximate sound or audible transition to wet.

## Verification and limits

The [scalar receipt](../validation/ti2-native-light-playback.json) separates
original comparisons, synthetic contracts, real resource checks, wrappers,
combined gates and retained failures. Firmware/tables/audio remain private.

Optimized and UBSan independent firmware checks each pass8192 Light graph
vectors:1048576 exact audio words and147456 graph-state words. The native
sample stream also matches that graph. The separate scalar1..4 prefix retains
643 unavailable Hard vectors; these are not reported as checked audio.

The native contracts include synthetic and real v1/v2 resources,3072 stream
vectors with v2, control/matrix endpoints, mid-vector edits, copies, reset,
resource downgrade rejection, Engine voice banks and actual Desktop Content.
ASan/UBSan passes the runtime,173 effects,256 imports and2520 Mix streams.
The Ring/Shifter-to-EQ composition explicitly includes the new native dry gain
stage, retaining its exact equality assertion. Standalone EQ, Phaser, delay,
send/return and linear filter-envelope fixtures explicitly bypass distortion
to preserve their declared isolation and original thresholds. Full-chain
features bind a synthetic native primary resource. The shared bank/Chord
comparisons pass the deferred Patch Volume gain buffer through the same API
path as the actual MPC worker coordinator, retaining exact PCM assertions.

The actual MPC class wrapper passes44.1/48/96kHz host rates with48kHz Engine
processing, MIDI, selected-state restoration and processing-allocation checks.
Missing primary data and valid old-v1 data independently reject wet Light.
Hard-only preservation passes16384 bit-exact stereo frames under O2 and O3
against the frozen pre-Light source at four rates, including automated controls,
reset, signed zero and nonfinite input. This is compatibility, not Hard fidelity.

The final fresh native `all`/`test` gate passes with251 compiler invocations,
including every corrected isolation/worker fixture and the actual CLI. A fresh
SDK native build using v2 passes all19 host checks with zero warnings/failures;
all2084 parameters restore and the state chunk re-saves byte-identically.
Its reporting script initially expected the word `failed` instead of the SDK's
`failures` and asserted after the successful run. A separate assessment retains
and classifies the complete actual result; no host check or threshold changed.
The prior Soft/Medium SDK state-byte warning remains retained and unlocalized.
Final DSP header/wrapper hashes match firmware/native/SDK snapshots, and the
final native gate matches the current C++ tests.

Retained failed attempts include the initial44.1kHz default-construction
rejection, the omitted native dry stage in the EQ fixture, a Mix test invocation
without its required arguments and a frozen-header compile without its relative
include directory. Complete-suite failures also retained stale portable-Light
admission and transparent-Mix0 fixture assumptions in EQ, Phaser, worker banking,
send/return and envelope scaling. Subsequent passing focused receipts retain their corrected recipes;
no assertions, thresholds or original samples were relaxed.

Full-preset sonic/listening parity, universal resource immutability, original
program-pool graph reuse/fades, canonical scheduling, ARM/device and physical MPC
CPU qualification remain separate. Hard's valid ordinary Drive/full signed24
input domain reaches live cells in the first four physical voice templates,
so a frozen Hard table cannot complete that domain's replacement. This domain
enumeration is distinct from measuring actual per-preset lookup-read traces.
All completed owned scratch is removed; private source assets and explicitly
required regression observations/resources remain local.
