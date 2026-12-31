# Native TI2 voice graph caller

`Engine::stepTI2CanonicalVoiceGraph` joins the actual P563DD primary source,
P56421 third source, P56430 first audio pass, subsequent control/audio passes
and P56482 graph return. It consumes the current canonical graph stream and
returns its actual continuation. This is a qualified canonical entry point;
ordinary MIDI/streaming playback has not yet been switched to this graph.

The caller publishes each successful stage into the same retained canonical RAM
before dispatching the next entry. The Engine uses its existing authenticated
control/source binding and an explicit oscillator code epoch. It introduces no
second resource bank, firmware interpreter, floating source bus or substituted
filter. Input register scratch retains the native continuation context; full
firmware volatile registers, condition codes and stack returns are not outputs.
Each failed stage preserves its journal, native context and result.

## Processing and state

The primary stage runs source-cache replay, envelope/LFO/matrix production,
P72F frontend preparation and the existing native primary vector. It saves the
actual source M6, part geometry and graph cursor. The third-source stage runs
native P4F946, including slave P4F92B, saw/pulse and spectral source-add loops.
It reads live pitch/wave tables, actual expanded histories, cold/deferred pitch
refresh and mutable tap stores, and accumulates into the current Y:C00 vector.
Original disabled-model, disabled-mode and zero-amplitude skips are retained.

Audio stages execute the existing noise/excitation, drive, first filter,
saturation, second filter and output owners. P530E7 stepping uses actual DSP
addressing, including aligned next-region advances; mathematical modulo is not
a compatible replacement. The caller runs actual BFB primary-to-secondary
snapshot and C0E secondary smoothing service between passes. Ring observation
uses original R7 and canonical ring words, never native elapsed CPU time.
P56046/P56052 unpack/pack the temporary B59 physical record when selected.

The joined graph exposed two Split frontend defects: Y46A52 must contain the
short Q16 value `0x10000`, and X566C4 must contain `0x50201`. Both now have
regression assertions. Earlier source-only checks did not exercise this join.

## RAM transactions

A valid 512-frame pass can exceed 8,192 individual stores. DSP Lab's pinned
`LatestWriteJournal` retains one final word per canonical physical address only
inside the audio stage. Every intermediate read still sees the current staged
value. Successful completion appends the final image to a copy of the caller's
ordered prefix and publishes it atomically. This coalescing is restricted to
plain audio-kernel RAM; receiver/queue callbacks retain every write event.

Canonical ordered journals use DSP Lab's `IndexedWriteJournal`, preserving the
complete event sequence, duplicate counts, capacity failures and newest-value
lookup while avoiding repeated reverse searches. This changes storage/lookup
cost, not signal arithmetic or publication order. Both mechanisms are in
published dependency `2e35916d3851c3bec6376e650f4eb9b99b56c6a6`.

Synthetic native tests compare all three 512-frame audio entries against a
32,768-entry serial journal. The fixtures execute drive, Moog and rectifier
processing: 8,282/8,281 ordered stores become 2,109/2,108 final stores, with
identical RAM/context and continuations. The original 8,192-entry ordered API
still rejects these passes atomically. Prefix/alias forwarding, missing-word
failures, full outer-journal rollback and zero allocations pass at O2 and UBSan.
Secondary replay tests also cover active positive/negative ramps, target
clamping, callback stores, suppression/mode gates, snapshot forwarding and
rollback. These synthetic checks establish transaction contracts, not firmware
sonic parity.

## Firmware comparison

The initial full cohort runs 1,024 fixtures, four retained graph visits each,
with a separate native RAM bank initialized by the same explicit fresh-MMU
fixture and ordered loader stores. Native journals alone update that bank;
there is no post-visit reference feedback. The original runs uncut P563DD through
its graph return. All 4,096 visits pass 47,777,376 exact tracked-memory/source
checks with maximum word error zero, including nonzero source output.

The declared cohort uses ordinary primary oscillator code, 512 source frames,
part passes from 4 through 512 frames, two external part identities, all 55
physical identities, fourteen matrix destinations, live source/noise histories,
filter routings, saturation branches and ring offsets. It retains source cache,
physical/expanded state, source/output vectors and graph scheduler words across
visits. This is neither every oscillator graph/code epoch nor a complete
MIDI-to-MAIN-effect renderer comparison. The initial cohort suppresses active
secondary callbacks and uses unpacked physical records.

A separately declared cohort enables the secondary queue with positive/negative
ramps, owner selection and mode gates, and uses temporary packed records in
one third of fixtures. O2 and UBSan each pass all 4,096 visits and 47,920,900
exact checks, including 72,768 replay callbacks and 1,368 packed-state visits.
The native bank remains independent through every graph. Reference diagnostics
report zero emulator faults and genuine MMU mapping; no fitting is used.

The standalone OSC3 oracle passes 8,192 visits (7,600 active), 9,587,536 exact
checks, 696 phase crossings and 1,642 pitch refreshes in both optimized and
UBSan builds against the published dependency. It covers source modes through
70, 64–512 source frames, all 55 physical identities and actual descriptors.
That component oracle starts each candidate visit from the original pre-visit
RAM; independent retained native state is established by the graph cohorts above.

The first full run retained a genuine audio-journal capacity failure. A later
run timed out after 600 seconds. An indexed-log run was stopped after 1,024
passing visits to replace the fixture's sparse RAM map with the existing
canonical RAM owner. The full dense-bank run above preserves initial words,
seed, histories and cohort. Private receipts retain failed attempts, source and
binary hashes, firmware/library identities, commands and workspace cleanup.
The first full native build then exposed concrete allocator/test journal type
coupling. The TI linked allocator now accepts the caller's journal policy;
startup snapshot staging and the live-control test use their actual canonical
journal aliases. No assertion, store order or capacity behavior was changed.
Focused note-owner, startup, control, source initialization and binding tests
pass after that interface correction. The complete `make -j6 all test` gate
then passes all 209 compiler invocations, with unchanged source hashes and
removed temporary binaries/build link. The default-render compatibility probe
also preserves all 15,360,480 bytes against checkpoint `7720060`; this is
compatibility evidence, not TI2 sonic parity. No excluded fixture or altered threshold
was used to obtain the pass.

```sh
python research/check_canonical_voice_graph.py \
  --firmware /path/to/Access\ Virus\ TI.bin \
  --original-source /path/to/gearmulator \
  --original-build /path/to/reference --output /path/to/fresh-receipt.json
```

Use `--replay --packed` for the separately declared active-secondary/temporary
physical-state cohort and `--ubsan` for undefined-behavior instrumentation.
Firmware reference checks require genuine DSP MMU mapping. Extracted resources,
raw disassembly and binaries stay private; disposable workspaces are removed.

## Remaining ordinary playback integration

Complete native startup/program construction, note/physical ownership, the
other oscillator graph entries/code epochs, retained graph lifecycle,
quality/Unison, MAIN effects, host controls and streaming output still need to
be connected and qualified together. The normal renderer continues to select
approximate paths. This graph work does not complete the user's request to
remove all production fallbacks and must not be advertised as doing so.
