# Native TI2 MIDI controller routing

The canonical MIDI router owns the original controller and program-message
targets internally, alongside its existing part-note and program-note owners.
The retained note queue uses the same composition for embedded MIDI. A supplied
downstream policy cannot replace these native targets, including after an error.
Ordinary continuous playback and complete synthesis/effect fallback removal
remain unfinished.

The [source-clock/MIDI frame](ti2-native-source-midi-frame.md) builds on this
owner to carry actual queued work into pre-serial global preparation. That
integration has its own qualification and does not change this checkpoint's
earlier validation scope.

## Owned entries

| Entries | Native processing |
| --- | --- |
| 519BA, 519CE | Controller and alternate-controller eligibility, actual descriptor selection and 51A10/CB4 continuation |
| 519D6, 519D9 | Pressure and original bend arithmetic, followed by native control publication |
| 54FF0, 55991, 55AA5 | Matching-program controller/value processing, descriptor search, immediate receivers, smoothing records and actual allocation |
| 19B | Original protocol reset and queue-word publication |

Program-message receivers compose the actual 519B2 store, six system-value leaf
stores, 53319 key scaling and the maintained native receiver services. Those
services retain their control laws, source contexts, work records and atomic
error behavior. They do not manufacture a successful callback or default value
when an input or receiver is unavailable.

`ti2_canonical_system_values.hpp` owns the six literal 5197F, 50EEC, 50EF0,
52226, 52557 and 53210 leaf receivers. They preserve the original limited A
transfer and X/Y destination, and leave represented registers unchanged. These
data-only bodies require no program-memory read or invented return stack. The
cold-default catalog shares this owner instead of duplicating those stores.

## Dependencies and transactions

Caller-owned X/Y RAM, original registers, the ordered write journal, real C2
transmit state, actual entry SSH/LA and explicit visit budgets retain their
existing meanings. Controller/program processing additionally takes a separate
P-memory view for its original receiver and quantization dependencies. Native
C++ implements the bodies; the plugin does not link or run a firmware emulator.

The Engine exposes the same dependency explicitly:

```cpp
engine.processTI2CanonicalMidi(entry, state, read, program, writes, calls,
    actualEntryStack, actualLoopAddress, maximumVisits, maximumNoteVisits);

engine.processTI2CanonicalNoteQueue(entry, state, read, program, writes, calls,
    result, actualEntryStack, actualLoopAddress,
    maximumVisits, maximumDescriptors, maximumNoteVisits);
```

The older overloads retain note/protocol handling without a P view. They reject
controller/program dispatch that lacks its required code dependency; they never
redirect a known native target to an accepting policy. Other indirect targets
retain the explicit value-policy interface. Context-aware policies receive the
reached SSH/LA through the upstream six-argument interface; missing actual
context is an error. Four-argument policy compatibility is preserved.

Native status, RAM, C2, result counters and source-context observations publish
together. Missing reads/code/context, unsupported addressing/receivers, visit
limits and journal capacity reject the complete transaction, including nested
queue/program work. No host allocation occurs in processing. Handler counters
and their reached stack/LA are observations of the native composition, not an
inferred CPU or peripheral clock.

## Qualification boundary

The maintained reference drivers are `check_canonical_system_values.py`,
`check_canonical_midi_controls_router.py` and
`check_canonical_midi_control_queue.py`. They preserve independent original
memory/register comparisons and run the actual Engine MIDI/queue contracts.
The preceding program-message, program-note and retained-parent cohorts remain
separate regression checks. Reference execution requires a genuine MMU mapping;
a sandboxed `shm_open` failure is invalid reference evidence.

Both optimized and sanitized builds pass each of the following independent
original/native cohorts. Counts describe one build; overlapping cohorts are
not added together. All require exact represented-register and physical-memory
agreement, with maximum error zero.

| Cohort | Scenes | Retained visits | Exact checks |
| --- | ---: | ---: | ---: |
| Six system-value leaves | 384 | 1,152 | 1,207,990,656 |
| Matching-program routing and protocol reset | 1,344 | 4,032 | 4,227,972,672 |
| Controller and embedded-queue routing | 2,284 | 6,852 | 7,185,042,228 |
| Program-message regression | 832 | 2,496 | 2,617,313,088 |
| Program/part-note regression | 1,024 | 3,072 | 3,221,310,360 |
| Retained queue parent | 2,048 | 6,144 | 6,442,627,466 |
| Global reset | 288 | 864 | 905,992,992 |
| Global frame before serial | 528 | 1,584 | 1,660,988,736 |

The reset composition now uses internal native handlers and a rejecting terminal
policy: 14,976 native handler visits and zero external callbacks per build.
The full native `all test` gate passes all 342 build targets. Native contracts
also exercise explicit P/C2 dependencies, reached caller frames, allocation-free
processing and atomic failure after nested work. Each completed reference run
removes its disposable workspace and verifies unchanged source/reference inputs.

The final native MPC SDK run passes all commands, including 49 skin checks,
controller/Matrix/preset fixtures and the actual bundle's 19 host checks. It
restores all 2,184 parameters and re-saves the 84,321-byte state chunk identically.
Six empty-name warnings remain. The combined source uses public main 7225d4d4;
its native core is identical to the complete native gate. See the
[scalar validation and retained failure history](../validation/ti2-native-midi-controller-routing.json).

Earlier SDK runs remain recorded. SDK23 failed one Matrix-search row-cache
timeout; three unchanged-predicate replays and the final complete SDK run pass,
but that intermittent result is not declared fixed. SDK26 and three focused
replays exposed an older browser fixture's assumption that full preset recall
clears its search. Main 16c9dbfc deliberately preserves browser filters. The
fixture now verifies that preservation and clears the query through the actual
keyboard before continuing every original active-preset and Soft Knob check.
The production browser and its timeouts are unchanged.

Complete byte intake, actual DMA/serial/timer/IRQ parent epochs, ordinary
retained startup/cache/compiler/voice/output activation, remaining normal
source/effect approximations and full-preset TI2 comparisons remain open.
Component qualification does not establish desktop VST3, ARM/device, listening
or CPU-performance qualification.
