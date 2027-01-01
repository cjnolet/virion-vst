# Native arpeggiator State and global program iteration

The subsequent [native note-on join](ti2-native-note-on.md) replaces the external
53379/5348D onset/legato calls with built-in native processing. Its independent
1152-scene cohort exercises real onset and actual stack/loop context. The
880-scene cohort described below retains its original suppressed-onset scope;
it remains a regression for the earlier arpeggiator bodies.

`ti2_canonical_arpeggiator.hpp` supplies23 actual entry bodies around5148C,
including560A6 global iteration, original musical-clock/history arithmetic,
lookahead smoothing, factory/user pattern compilation, transport alignment,
pulse/rest/onset ordering, key compaction, strict duplicate selection, random
selection, octave/direction boundaries, note-word formation and output gates.
It reuses the existing native part/program selection,5419E admission,535AF
physical release and4FE7E shared noise owners. It executes native C++ and reads
current memory; it does not run a firmware interpreter or invent patterns,
notes, PRNG state, musical phase or elapsed CPU time.

`process` is allocation-free. It accepts the optional original return stack and
loop address after the visit limit (default 4096). It commits represented registers, journal, value-owned
Calls and Result together. Missing words, invalid inputs/addresses/addressing,
capacity, loop/callback budget exhaustion or rejected downstream processing
preserve all four outputs. The visit budget is not an instruction/CPU count.
Actual ordinary arithmetic, valid physical/key bounds and original caller
registers are required. Calls must be an allocation-free value policy.
Onset/legato, release and echo operations now use native owners in the same
provisional epoch. The legacy Calls policy is retained for API compatibility
and is never invoked. The native owner uses the caller's return stack and loop
address, including the original frames pushed by the program and chord calls.
This carrier leaves status flags and peripheral scheduling with its caller.
The earlier scheduled-note trace covers those call frames. [Scheduled note verification](ti2-native-arpeggiator-keys.md#scheduled-notes)

The original comparison retains independent RAM and every represented register
through880 scenes and2,640 visits. Required positives cover all23 entry PCs,
341 factory/custom compile entries,116 user preprocess entries,371 pulses,
186 serviced program visits,128 actual silent-chord onset loops and102 nonpart
type skips. It covers both part regions, loaded program aliases, modes0..7 in
the actual global guard, local/global transport clocks, up to16 keys, released
entries, duplicates, lookahead changes, raw note-word fractions, octave bounces,
stock factory patterns, synthetic triples and original-format user data.

Note-voice calls are suppressed by the original mode51607 gate or actual zero
velocity for chord controls. Original handlers are not patched or replaced by
successful probes. The real5419E/535AF calls execute. Full note-voice callback
processing, key-on/off input frontends and complete native MIDI-to-output
streaming remain separate joins; this cohort does not qualify them.

Optimized and ASan/UBSan runs each pass2,768,311,920 exact physical-memory/State
checks with zero error and maximum822 ordered writes. Native contracts check
literal user/compiled streams, empty-key physical release, duplicate/octave/
compaction results, pending pulse/compiler inputs, late missing/capacity/budget
rollback and zero allocations. The updated native contract also rejects missing onset memory atomically even
when an accepting legacy callback is supplied; that policy remains untouched. See the
[scalar receipt](../validation/ti2-native-arpeggiator-state.json).

Two invalid fixtures are preserved. Direct5148C was initially given mode7,
which its actual560A6 caller excludes; the original reached DEBUG/uninitialized
allocation. Direct calls now use the actual0..5 caller modes, while the global
cohort retains0..7 guards. Another direct compiler timeline reused returned Y1
pitch/release scratch as the next flags input, producing an original FF0000
read. Each direct compiler/user invocation now receives its declared authored
flags, as actual callers do. Neither correction changed native processing or
the exact threshold. Passing base, compiler, bounce/chord and type expansions
remain separate receipts.

This adds native callable processing and global iteration; it does not remove
all ordinary playback fallbacks or establish complete-preset parity. Existing
full native/SDK gates cover unchanged earlier runtime inputs. This additive
owner has its own fresh optimized/sanitizer builds, not a claimed full302-target
native rerun. Private firmware/resources and useful failed diagnostics remain
local; disposable builds and superseded prototypes were removed.


The subsequent [incoming-note integration](ti2-native-note-input.md) supplies
native 516A4/516AE key input, 51772 release, 5179C hold, 517A6 latched release
and 517BC held cleanup. It composes actual special-keyboard and physical note
owners through the incoming part-note frontend and canonical MIDI router.
These CPU-body comparisons retain ordered DMA commands where present; they
do not qualify real DMA completion or its parent instruction/IRQ schedule.
