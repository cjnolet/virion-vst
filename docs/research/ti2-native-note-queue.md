# Native TI2 retained note queue

`ti2_canonical_note_queue.hpp` implements the actual retained 53C6F preparation,
53CDC dispatch and six packet consumers. Physical notes, program work and
embedded MIDI compose the maintained native owners. An accepting external
policy cannot replace those note handlers, including after a native failure.
The subsequent [native controller join](ti2-native-midi-controller-routing.md)
also owns standard controller/program/protocol dispatch. Other indirect MIDI
handlers retain explicit transactional policies.

## State and processing

The caller supplies canonical RAM, the ordered journal, actual registers,
optional transmit-control C2, actual entry SSH/LA and explicit work budgets.
The native parent preserves the original marker check/resynchronization,
selected-program capture and replay, retained header transfers, clock adjustment
and read/write cursor publication. It does not infer an instruction or device
clock from completion of a C++ function.

Dispatch preserves both tag guards and their actual load order. A lower tag
returns before the handler-table load; an upper tag still reads its table word
before returning. Unknown in-range handlers reject atomically. The six real
packet classes retain on, off, clear, hold, release and negative-status embedded
MIDI. Payloads use the original 32-word strides. Onset subtracts the original
constant from the raw accumulator timestamp and stores A1; no host timestamp
substitution is used. Empty selected programs retain the original descriptor
search, feedback publication and stop behavior.

Program packets use real work creation/release and retained mono histories.
Physical packets use actual 53385/5356B and their real 53D85/53DA0 caller frames.
Embedded MIDI invokes actual 52CAD beneath 53E0F and preserves nested 56061,
56078, 52D38 and 51726 source contexts. Native transmit results update the
explicit C2 shadow. Missing C2 is an error, including ordinary queued MIDI
transmission without an arpeggiator echo. A prior valid shadow is never
replaced by an invented reset value.

Registers, memory, C2, dependency-policy state and observations publish together.
Missing input, invalid context/addressing, unsupported handlers, visit budgets
and finite journal capacity reject the entire call. The runtime allocates no
host memory and never converts an admission failure into a successful silent
note or substitute algorithm. Public observations distinguish direct physical
and program totals from the last embedded MIDI message.

`Engine::processTI2CanonicalNoteQueue` forwards the same caller-owned endpoint.
This is callable native processing, not evidence that ordinary playback invokes
the complete retained queue/global/serial schedule. The older frame-service
traversal and its explicit downstream policies are not made fallback-free by
exposing this endpoint. Their final retained runtime join remains separate.

## Original comparison scope

Independent firmware cohorts preserve existing cases and compare unmodified
FORCE_INTERPRETER/MMU CPU execution with native memory/register state across
three retained visits per scene:

| Cohort | Scenes | Checked values | Maximum provisional writes |
| --- | ---: | ---: | ---: |
| Program/control packets | 448 | 1,409,322,432 | 804 |
| Physical packets | 512 | 1,610,652,678 | 263 |
| Embedded program/part MIDI | 1,024 | 3,221,313,842 | 925 |
| Mixed direct packets followed by MIDI | 2,048 | 6,442,627,466 | 1,645 |
| Retained parent plus mixed/MIDI streams | 2,048 | 6,442,627,466 | 1,663 |
| Parent header/capture/replay/resynchronization | 512 | 1,610,654,208 | 829 |

These private qualification runs have zero mismatches. The physical cohort
independently witnesses the actual 53D85 source context. The mixed cohorts
preserve 1,024 preceding MIDI cases and add 1,024 actual program/physical
on/off/clear streams before embedded MIDI; they retain 8,827 part-note calls,
1,620 physical allocations/initializations, 168 echoes, all three entry-context
forms, 2,879 program-note calls and 384 program work creations. The separate
parent-state cohort witnesses 1,152 captures, 256 replays and 384
resynchronization calls, including loaded/unloaded program banks and selected
empty-program search outcomes.

Firmware resources, detailed instruction listings and private receipts remain
ignored. Scalar maintained-integration evidence records source, fixture,
reference-header/archive and dependency provenance separately from these
private candidate runs. Native literal/sanitizer contracts check zero
allocations, real source frames, C2 authority and complete late rollback.

Real onset DMA DCR-write parent epochs, serial/timer/IRQ timing, complete byte
intake, ordinary continuous startup/cache/compiler/voice/output activation and
normal synthesis/effect substitutes remain open. These call-boundary checks do
not qualify full-preset TI2 sound, desktop VST3, ARM/device or CPU performance.
Complete fallback removal remains unfinished.


## Maintained integration qualification

The [scalar validation](../validation/ti2-native-note-queue.json) records all six
maintained original-reference cohorts in optimized and sanitizer builds. Every
driver also builds and executes both the packet contract and actual Engine
parent/MIDI integration contract. The complete native gate passes318 fresh
compiler invocations. The merged main preset-picker UI is qualified with actual
SDK host, native skin, picker Undo, Matrix search, compact/full/XPL adapter and
preset checks. SDK16 reports19 passed,0 warnings,0 failures. Prior SDK13 live
visual timing mismatches remain retained; passing subsequent runs do not erase
that limitation. Assertions, seeds and thresholds were not relaxed.

The initial native capture/replay literal incorrectly observed live lane fields
after physical onset updated them. Its isolated replacement ends with an empty
packet stream while retaining every separate onset/MIDI positive. Firmware
comparisons and production processing did not change. The failure, diagnostic
and exact reconstruction patches remain private. Thirty-eight superseded
program-note/queue prototype files were removed after maintained promotion,
with hashes and a reconstruction patch; active jobs use maintained code.

The [post-main integration receipt](../validation/ti2-native-note-queue-main-merge.json)
records 320 native build/test targets and refreshed optimized/sanitized original
MIDI/program and retained-parent comparisons after the native-coordinate merge.
The SDK exposed a shared-picker viewport recall defect: the selected ordinal
survived, but reconstruction moved its highlight to the bottom row. Restoration
now retains the saved visible row. The original seed1234 host check restores all
2,094 parameters and re-saves an identical 84,321-byte chunk.

Additional profile-correct wrapper checks exposed a separate matrix edit defect:
amount edits copied a deferred destination mirror and could replace the current
route with Off; destination edits also copied the amount mirror. Each edit now
updates its own raw field. Both stale-field directions, all seven viewport row
positions, legacy popup concurrency and the existing TI-only playback assertion
pass under production optimization. The receipt retains the original failures
and the initial invalid compact/legacy fixture assignment. The SDK result above
precedes the independent-field correction; final combined qualification remains
separate from this focused checkpoint.
