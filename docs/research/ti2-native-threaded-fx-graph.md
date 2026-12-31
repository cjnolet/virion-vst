# Native shared LFO and classic FX graph

`Engine::processTI2CanonicalFXGraph` joins original P5634A shared-LFO work,
P56373 matrix publication, P5638E EQ/phaser, P563AF classic delay/reverb and
P563C6 postmix. It also accepts the four recovered gain/mix/ramp graph nodes.
These are native signal-processing bodies. Firmware instructions and the
original processor library are used only by private reference comparisons.

The graph consumes the caller's current canonical RAM, arithmetic-mode
projection, actual entry SSH and actual loop address. Threaded jumps retain
that entry context; each native owner constructs only its concrete nested
return/loop frames. Live matrix and CB4 callbacks use the native receiver
registry, including original current-program words and ordered stores.
Unknown nodes, missing late words, unsupported callbacks, stack exhaustion and
node/journal budgets reject atomically. No alternate DSP path is selected.

The shared-LFO owner covers seven original waveforms, synchronization and
initialization helpers, and the actual note-flush/CB4 tail. It keeps an unknown
copied full SR private while independently classifying its live E condition.
DSP Lab supplies the pure accumulator classifier; Virion owns the actual
liveness and call-context rules. No fabricated complete status word is passed
to a complete-register owner.

The EQ/phaser owner generates current coefficients from actual controls and
tables, processes original histories, supports six phaser stage counts and
executes the real allocation path. The classic delay/reverb owner includes
the concrete aligned allocator and tap producer, positive delay, negative
reverb variants, lattice histories, original wet/dry ordering and checked-null
allocation effects. Postmix retains its authentic descriptor families and
uses strict descriptor admission in the joined graph.

The published shared dependency is
`6250403bde67f4715bdb65bd2812be23cd615b2d`. It retains the previous journal
implementation while adding the maintained raw56 classification/status/shift
helpers. Its remote installation is recorded. The cross-pin raw renderer probe
is identical across15,360,480 bytes. This is compatibility, not TI2 parity.

## Reference qualification

Native RAM is independent after the declared fresh allocation/loader setup.
Authored fixture writes update both sides; later original RAM is never borrowed
to repair a native result. The EQ, reverb and joined probes retain complete
physical P/X/Y images. Native data/address/accumulator state and original
continuations, arithmetic-mode projection, LA/LC/SC boundaries are checked.
The native register carrier does not promise a reconstructed complete SR.

- Shared LFO:57,344 visits,614,341,376 checks,448 complete image scans and eight
  consecutive frames per fixture; all seven waveforms and live E0/E1 cells.
- EQ/phaser:6,144 visits,6,450,523,184 checks,192 actual allocations, all six
  stage counts, seven waveforms, highpass and zero-gain return paths.
- Classic delay:2,048 visits,2,148,817,296 checks,256 allocator calls and160
  observed null paths; all seven delay LFO waveforms execute.
- Classic reverb:2,048 visits,2,149,902,221 checks,224 allocator calls and128
  observed null paths. The negative reverb cohort does not execute LFO waves.
- Joined delay:1,280 visits,1,345,233,601 checks and25,664 native callbacks.
- Joined reverb:1,280 visits,1,345,911,713 checks and25,664 native callbacks.

The optimized and sanitized joined comparisons call the actual public Engine
entry. Each includes64 late rollback checks and the original24/4 descriptor
head census. Allocated layouts run four retained frames; low/internal layout
fixtures cover their first frame only. These artificial entry fixtures do not
replace the complete part-context load needed for a subsequent low-bank frame.
Native ASan/UBSan contracts cover168 combinations, all five nodes, zero
allocations, exact five-node admission and late callback/policy rollback.

An initial instrumented probe exceeded its200-second build limit before any
native result. The probe now reuses one journal type and one reader type,
avoiding duplicate receiver-registry template instantiation without changing
the cohort, missing-memory interventions or capacity semantics. That timeout
is retained as build evidence, not a fidelity failure or processor result.

```sh
python research/check_canonical_threaded_fx_graph.py --component both \
  --warm-frames 4 --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/provenance-verified-interpreter-build \
  --output /private/fresh-receipt.json
```

Add `--ubsan` for the sanitized comparison, or `--native-only --ubsan` for
ASan/UBSan transaction contracts. Component scripts retain their separate
entries. All generated seeds, binaries and compiler scratch use DSP Lab
workspaces and are removed. Scalar evidence is indexed in
`docs/validation/ti2-native-threaded-fx-graph.json`.

## Remaining production work

The reference is a paused PeripheralsNop interpreter with qualified archives
and genuine MMU mapping. Active external-input processing is still explicitly
excluded. The complete MAIN constructor/selected modern FX graph, program/event
ownership and streaming activation remain unfinished. Ordinary `Engine::render`
still uses approximations. This graph qualification is not removal of ALL
production fallbacks, full-preset parity, host validation or hardware timing.

The final combined `make -j6 all test` gate passes 226 compiler invocations
and all native tests. Its DSP Lab build workspace and temporary build link
were removed after the run.
