# Canonical held-note transposition

`ti2_canonical_held_note.hpp` implements the P52CC9–52CED held-note table
operation. Note-on finds the first empty record; note-off finds the first
matching incoming pitch, clears its active pitch and reloads the original
channel/transpose words. Both paths apply the actual transpose and lower
pitch clamp. A full or unmatched table retains the original fall-through
behavior. Sixteen hardware-loop iterations remain distinct from three-word
records reached through actual M2 addressing.

`held_note::process(actualComparisonLess, registers, read, journal)` consumes
the actual incoming CMP less-than condition from P52CBE. It requires the full
canonical register carrier and raw M2. Flags and stack belong to the caller;
the argument is not an inferred note type. Reads use canonical X memory and
forward pending stores. The helper uses DSP Lab's published DSP56300 address
advance API for both postincrements and record stepping. It preserves all
unmodified registers and publishes journal/register changes atomically.

The comparison runner uses the original P52CBD/P52CBE prefix to establish the
condition, then executes the uncut original leaf. Its 4,096 scenarios cover
note-on/off, empty/full/matching/unmatched tables, clamp behavior and 16 M2
profiles, including linear, circular, bit-reversed and multiple-wrap modes.
It compares the held table, all touched reads/stores and the full returned
register carrier. Native contracts cover insertion/removal, forwarding,
missing-data/capacity rollback, malformed words and zero allocations.

This is a MIDI-routing component, not a complete P52CAD router. Protocol
output, internal mirror dispatch and retained-part routing have separate
ownership. No unavailable downstream call is treated as a successful no-op.
Firmware and decoded words remain private. Temporary seeds/binaries are
removed by the runner, including failures.
