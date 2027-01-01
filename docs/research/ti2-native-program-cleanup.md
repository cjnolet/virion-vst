# Native program-cleanup CPU bodies

`ti2_canonical_program_cleanup.hpp` implements the original P542B8 CPU
composition and its remaining cleanup bodies. The supervisor dispatches these
entries directly in native C++; it does not use successful service placeholders.

| Entry | Native behavior |
| --- | --- |
| P51ACD | Clear seven-word matrix rows owned by the actual part, across sixteen rows |
| P56261 | Select the retained physical part, clear its rows and restore selection |
| P55ADD | Detach and release the actual nine-word record list |
| P548BE | Advance and release the actual three-word record list |
| P54691 | Clear matching retained selection and release actual extra-work resources |
| P5C85E/P5C867 | Test the grain owner and publish its actual DMA-control bit clear |
| P55132 | Reset the control-graph builder only for its actual program owner |
| P542EB | Unlink neighbors/current head and clear the saved-program context |
| P54BFC | Authenticated literal RTS |
| P54BFD | Separate matching-owner clear; distinct from P54BFC |
| P542B8 | Compose context, counters, physical cleanup, lists, retirement, source-buffer clear, notification, unlink and resource-chain releases |

Existing native context, retirement, allocator/free-table, source-buffer and
frame-notification implementations are reused. List reads precede payload
poisoning and release, and ordered stores retain the original intermediate head
updates. Missing input, invalid lists/modifiers or insufficient capacity reject
the entire call, including late failures after unlinking. No original owner,
clock or allocation is substituted.

The DMA stop reads the real X peripheral word before staging its bit clear.
An absent peripheral word rejects without publishing the preceding owner-flag
clear. Its journal is a CPU command stream: the executing resource/peripheral
owner must publish commands and serialize actual events. Queuing or disabling
DMA does not claim that resource reclamation has completed.

The native contract checks matching/foreign part rows, small list frees,
peripheral read/modify/write and missing-input rejection, counters, neighbor
unlinking, empty-chain composition, capacity/input rejection and allocation-free
processing. It is included in `ti2-completion-test`.

The original comparison checks the supervisor binding across 768 declared
ordinary-mode scenarios and 805,330,176 exact checks, with zero differences
under UBSan. It compares physical P/X/Y, all R/N/M, data and accumulators, the
actual DMA-control word, and original stack/loop/interrupt boundaries. Circular
M5 fixtures check the row clear's indexed reads, LUA and postincrement behavior.
The cohort uses synchronous small frees, inactive DMA control and empty deferred
chains. It does not qualify active DMA shutdown, nonempty deferred-chain event
ownership, or establish that every synthetic modifier belongs to a real frame.

The expanded supervisor cohort additionally executes 512 actual DE0 cleanup
visits, covering the stopped-program and expired-deadline branches. It stops
at the real P53859 boundary before the cache call. All 4,864 supervisor scenarios
and 5,100,419,584 exact checks pass. Native cleanup is therefore connected to
those CPU paths; the complete asynchronous supervisor owner and ordinary Engine
playback remain unfinished.

Reproduce with the pinned DSP Lab dependency and matching verified interpreter
archives, supplying the original firmware locally:

```sh
python research/check_canonical_program_supervisor.py --program-cleanup \
  --force-interpreter --ubsan --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/provenance-verified-interpreter-build \
  --output /private/fresh-cleanup.json
```

Omit `--program-cleanup` for the expanded supervisor cohort. See the
[combined validation receipt](../validation/ti2-native-retained-tail.json).
No frontend controls, parameter identities or installed wrappers change here.
Complete TI2 control mapping remains unfinished.
