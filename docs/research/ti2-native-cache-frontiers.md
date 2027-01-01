# Native cache workspace and metadata frontiers

`ti2_canonical_cache_workspace.hpp` adds the full canonical register carrier
to the original workspace-save P5FDFB, packed-spectrum decode P5FDB1 and
metadata-construction P5FC4F processing. These native C++ bodies preserve the
actual low/checked-high allocations, memory transfers, packed-word lookahead,
unwritten padding and returned R/N/M, data and accumulator values.

The joined `prepare()` path starts at P5FC2A, scans the actual pending table
through its inclusive last row, reads the selected packed header using the
caller's modifiers, and runs save, decode and metadata on the same forwarded
canonical memory and register state. An empty table reaches the actual shared
RTS at101. Missing input or journal exhaustion in any joined body rolls back
the entire prefix and its result. No table row is supplied by a fallback.

`restorePrefix()` implements P5FE2E up to its tail jump to P53BDC, retaining
read-before-write behavior and the actual source/destination modifiers. Its
3584 workspace stores and returned release arguments are a prefix: the
executing resource owner must still admit the release and peripheral phase.
It does not report that workspace reclamation has finished.

`budget()` reconstructs the original entry and per-frame budget prefixes at
P5FBAC/P5FBBD using P55267 and the actual executing R7. The 0x700000 threshold
is inclusive. The result identifies the actual shared RTS, pending preparation,
saved-work resume, next frame or pause-restore instruction. Host elapsed time,
callback length and guessed processing cost are not inputs.

`age()` preserves the countdown, one original row visit, or the post-release
continuation. Retained and expired cache ages keep their original bit-zero
handling, increments, decrements and cap. Expiration stops before the genuine
resource JSR at5FC01 with its real release arguments; it does not claim a
successful reclamation. Rows are separate publication boundaries so the
executing owner can admit actual DMA events between them.

Metadata construction returns its real continuation. A successful allocation
reaches budget entry5FBBD; the original checked-null result reaches cleanup
entry5FBC5 with its preceding stores preserved. Neither continuation completes
the cache service. Missing/malformed inputs or journal capacity errors roll
back the prefix, registers and returned continuation together.

These are declared ordinary56 entry fixtures with caller-owned canonical RAM
and modifiers. The save/decode helpers return through the original RTS. The
metadata comparison stops at the complete prefix's natural continuation and
checks the retained caller stack depth, LA/LC and physical RAM. Nonlinear
modifier fixtures check address composition; they do not establish that those
modifiers belong to a real cache-service invocation.

`ti2_canonical_cache_service.hpp` now composes the canonical CPU frontiers,
native FFT and resource release into a staged P5FBAB service. Each call uses
the actual R7 observed at that publication boundary and returns the complete
register carrier, memory/resource plan and literal peripheral commands. The
caller serializes publication and genuine events through the existing event
adapters. CPU return leaves queued blocks pending until their actual completion
event is admitted. Idle, budget pause and checked allocation failure remain
distinct outcomes. Allocation failure executes its original restore/free return
without adding a clear-active store.

Selection, save, decode and metadata remain separate publication stages. The
first joined candidate exhausted the control journal at source47. Separating
those stages exposed source56's spectrum payload exceeding that control
journal too. Decode now uses the existing wave-cache producer's dedicated
whole-spectrum journal and its unchanged bound. The supervisor journal and
existing capacity checks were not enlarged. Both rejected candidates remain
in private receipts.

The existing `wave_cache::service` remains available with its established
word/resource API. Its non-FFT prefixes do not promise a full canonical
register return. The new API explicitly requires coherent canonical allocator
and queue RAM; existing callers providing only a valid resource manager are
not silently reinterpreted as canonical callers.

This composition is not connected to ordinary Engine playback or a complete
executing supervisor owner. The retained-program tail after the cache and buffer
calls now has a [native CPU implementation](ti2-native-retained-tail.md).
No original DMA event, service epoch, register default or
successful external callback is manufactured to bridge those remaining gaps.

Run the focused original comparison using the pinned DSP Lab headers and
matching provenance-verified interpreter archives:

```sh
python research/check_canonical_program_supervisor.py --cache-workspace \
  --force-interpreter --ubsan --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/provenance-verified-interpreter-build \
  --output /private/fresh-cache-frontier-receipt.json
```

The standalone native contract is included in `ti2-completion-test`. It checks
late missing-word and capacity rollback, zero allocations, unwritten spectrum
padding, required lookahead, signed-byte magnitude symmetry, zero-count DO and
metadata success/null-allocation continuations. The separate original cohort
checks all physical P/X/Y words and every field of the register carrier.

The expanded UBSan reference cohort passes 1280 declared entry scenarios and
1342215680 exact memory/register checks, with zero differences. It includes
joined pending preparation, first/middle/last and absent pending rows, genuine
checked-allocation failure, aliased workspace restoration, the exact budget
threshold, zero-age expiration and retained/capped ages. Original SP/SC,
LA/LC and absence of pending interrupts are checked at these CPU boundaries.
These synthetic entry fixtures do not establish the missing complete-service
ownership or scheduling contract.

The separate raw-release comparison now checks all returned R/N/M, data and
accumulator values from `canonical_release` against original P53BDC execution,
and checks its RAM stores against the maintained resource-manager composition.
All 32 startup/allocation fixtures pass under UBSan, including CPU fill/free,
coalescing and large queued releases. DMA registers and a genuine pending
vector18 event are checked separately from CPU return. This does not admit a
completion event into the native cache automatically.

`ti2_canonical_cache_resources.hpp` composes those two release contracts. It
requires the actual queue busy word to agree with the supplied manager's DMA
identity, forwards preceding allocations, and returns both the resource plan
and complete ordered CPU trace. A newly armed DMA must agree with the four
literal peripheral commands. The caller publishes those complementary views
as one resource/peripheral action; publishing the CPU RAM trace a second time
would be incorrect. Missing source words discovered after the CPU prefix,
insufficient journal capacity and detached queue ownership reject atomically.
The separate native contract checks these cases and zero allocations. The
32-case original comparison runs through this composed API.

Run the staged service cohort with `--cache-service` in place of
`--cache-workspace`. The service's native contract checks late prefix rejection,
mode/done admission, allocation-free service and publication that retains the
real queued DMA owner.

The service reference cohort checks all physical P/X/Y RAM and full R/N/M,
data and accumulator values at its publication boundaries. It includes 1024
budget fixtures, 100 declared source identities, 1014 frames, 373 invocations,
273 pauses and 727 genuine DMA interrupts. The final UBSan run additionally
checks original SP/SC and preserved LA/LC at every compared CPU boundary and
a complete checked-null metadata-allocation invocation. It passes
21398916282 exact checks with zero differences. This is a declared ordinary-mode
component cohort, not full-preset audio, original hardware timing or ordinary
Engine activation.

The final run tracks all18237 native service-prefix calls, including every FFT
frame and resource release, and observes zero processing allocations. Reference
interpreter execution remains outside those native allocation checks.

Complete native control mapping is still unfinished; the
[supervisor activation contract](ti2-native-supervisor-activation.md) and
[frontend coverage audit](ti2-native-control-mapping.md) retain those limits.
