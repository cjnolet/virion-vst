# Native common-distortion stream checkpoint

`distortion_classic_word::CommonStream` schedules the recovered common56B80
graph one stereo sample at a time for selectors12..17: Wide, Soft Bounce,
Hard Bounce, Sine Fold, Triangle Fold and Sawtooth Fold. This removes the
64-sample buffering obstacle to integrating that graph into a sample-driven
native engine. This document records the component checkpoint at `f9d38291`.
The subsequent [native playback integration](ti2-native-common-distortion-playback.md)
replaces the ordinary Wide/Bounce/Fold paths. Engine-wide fallback removal is
still incomplete.

The stream uses the existing original control producers and transfer records,
DSP Lab's exact fixed-point filter/interpolation arithmetic, original gain
ramps, treble/high-cut histories, countdown gates and Wide's separate
current-plus-previous gate. It adds no buffering, inferred clock or fitted gain.
Controls remain fixed for each64-sample vector. The caller supplies actual
control coordinates, rate/global words and resources through `GraphVisit`.
There is no float bus conversion or guessed parameter mapping in this API.

`construct` explicitly initializes this native graph. `beginOriginal` generates
coefficients; `begin` accepts the explicit original coefficients. Both reject
an active vector. `step` returns one signed24 stereo word pair. A failed begin
preserves all state; a failed sample preserves both channels' histories and
the sample cursor. Earlier successful samples remain committed. This is a
per-sample transaction, distinct from `Graph::process`'s whole-vector rollback.
Copies include an in-progress vector and its gain-ramp accumulators. Processing
allocates no memory. Setup and each vector require shape-valid resources;
unavailable consumed folding cells reject the sample. Resources must remain
valid throughout a vector.

These six selectors use authenticated static folding records. Loader-only
extraction leaves mutable Wave Shaper data unavailable, with zero presence
masks. The scoped test never fills or consumes those missing cells. This does
not extend resource admission to selector6 or assert its mutable resource epoch.

## Qualification

The scalar [receipt](../validation/ti2-native-common-distortion-stream.json)
records the exact source/resource hashes and the measured cohorts. Optimized
and UBSan builds each passed:

- 49,152 retained common-graph vectors, checking6,291,456 original audio words,
  933,888 retained state words and196,608 original coefficient-producer words.
  The stream's outputs and every exposed history match the vector graph, which
  is independently compared with actual original instruction execution.
- 32,768 modern inner contexts, with65,536 control and2,097,152 audio words.
- 12,288 additional native stream/vector vectors and1,572,864 exact output
  words using the actual extracted resource files, plus history comparisons,
  reset, copy and retry checks. No allocations occur while processing.

The synthetic native contract also runs under ASan/UBSan. It tests a missing
folding cell after the left channel succeeds, a late coefficient failure,
invalid input, active/exhausted vectors, mixed/full-wet transitions, gate
expiration and constructing fresh histories. Synthetic resources establish
contracts rather than firmware fidelity.

The existing broad live-resource cohort also passed after the oracle change:
all nine selectors,73,728 retained vectors,9,437,184 original audio words,
1,474,560 state words and294,912 producer words, plus its original legacy,
guard, reset and native composition checks. Its sample/RNG sequence is unchanged.
The new scoped cohort is explicitly distinct because it omits the legacy
contexts and consumes a different subsequent RNG sequence.

Reference checks require genuine MMU mapping, matching FORCE_INTERPRETER and
DEBUGGER=0 headers/archives, empty stderr and zero emulator faults. Comparisons
allow zero word error and fit neither gain nor delay. DSP Lab owns temporary
workspaces; generated binaries, seeds and extracted test resources are removed
after each run. Private original context fixtures remain at their existing
retained locations.

Reproduce with the pinned build Python:

```sh
python research/check_distortion_common_word.py --common-stream \
  --firmware /private/path/Access-Virus-TI.bin \
  --original-source /private/path/gearmulator \
  --original-build /private/path/qualified-interpreter-build \
  --output /private/path/fresh-receipt.json
```

Add `--ubsan` for undefined-behavior qualification. Omit `--common-stream` and
supply the original `--live-context`, `--epoch`, `--core` arguments for the
unchanged broad fixture. The no-argument native test is registered in the
ordinary Makefile completion gate.

## Remaining integration

The following describes the original component checkpoint. The subsequent
[playback integration](ti2-native-common-distortion-playback.md) replaces these
six processors and recovers modern MAIN's actual offset producer; its remaining
owner/full-chain limits are recorded separately.

Ordinary `Effects` still uses approximations for selectors12/13/16 and the
generic tanh substitute for positive-Drive14/15/17. Its modern processors also
use the empirical `.30545` float/word scale. Connecting this stream requires
qualifying that actual input boundary, native parameter/matrix coordinates,
control cadence, before-high-pass/EQ routing, resource provisioning and
selector/program lifecycle. Reusing the fitted scale or inserting an arbitrary
replacement gain would not establish those contracts.

The wider source/control/filter/effect and ordinary canonical graph activation
gaps remain recorded in [the fallback-removal checkpoint](ti2-no-fallback-removal.md).
No full-preset, wrapper/device, CPU, installation or fallback-free-engine claim
is made by this component qualification.
