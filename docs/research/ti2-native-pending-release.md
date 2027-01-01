# Physical pending note-off service

`ti2_canonical_pending_release.hpp` implements P53632 and its actual P53045 and
P5650F callees. It scans the original physical pool, changes pending states in
firmware order, captures the actual release-queue payload, resolves real
part/program/expanded/work bindings and decrements the original program counter
only when the actual work state exceeds2. It consumes the explicit deferred
physical marker and marks its real paired identity for the next visit. Native
voice indices, amplitude, elapsed samples and guessed work addresses are unused.

The release queue scans all sixteen five-word records using the actual strict
comparison. If no sequence is below7F0000, incoming R4 survives; there is no
invented first-slot selection. The work owner's early return intentionally
leaves the selected program in R1. Only the actual decrement branch restores
the saved part. These returned-register differences are part of the contract.

The API is `process(Entry, Registers&, const Read&, Writes&, Result&,
unsigned maximumReleases = 55) noexcept`. Entries are `service53632`,
`queue53045` and `work5650F`; Result counts actual processed releases and work
counter decrements. Ordinary SC-clear mode and coherent actual bindings are
preconditions. Physical high-water spans0..55; zero skips the scan. The explicit
release budget rejects rather than inventing completion. Missing/invalid input,
unsupported addressing, capacity and budget failures leave State, journal and
Result unchanged. All pending writes and physical aliases forward immediately
inside the transaction. No allocation, firmware execution or external I/O occurs.

The maintained reference checker is `research/check_canonical_pending_release.py`.
Its independent RAM histories cover 320 scenes and 960 visits, including all55
physical identities, all three nested entry boundaries, real loaded/nonloaded
program bindings, deferred pairs, queue ties/no-candidate behavior, signed
sequence endpoints and repeated work updates. Thirty-two additional scenes
configure the full55-slot pool pending at once, with real work states and
counters. Each visit compares complete represented registers and physical
P/X/Y RAM, with original stack/loop/interrupt checks. Original memory never
repairs native memory.

Native contracts exercise real queue/work stores, pending-state forwarding,
deferred pair marks, the work early-return R1, retained R4 with no oldest
candidate, late missing-word/capacity/budget/input rollback and zero allocations.
See the [scalar receipt](../validation/ti2-native-pending-release.json).
Complete SR/SSH/LA outputs, arbitrary interrupts, ordinary playback activation
and complete TI2 fidelity remain outside this component's qualification.
