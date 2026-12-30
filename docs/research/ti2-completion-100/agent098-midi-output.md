# Canonical queued-event protocol output

`ti2_canonical_midi_output.hpp` composes P52430 through52448 with the existing
canonical note owner's P523B9 ring service. It emits all four original protocol
words, writes actual Y34, preserves signed pitch/velocity selection, restores
M0 from actual M1 and updates the pending serial control word. It consumes the
actual X480C9 prefix and X29 ring cursor. No serial or device I/O occurs in this
component; the outer owner publishes its pending peripheral context.

The original comparison executes the complete unmodified P52430/P523B9 path
with genuine MMU memory and real peripheral objects, without endpoint cuts.
Optimized and sanitized builds each pass4096 scenarios and2662400 exact
memory/register/peripheral checks. The cohort includes all encoded status
bytes, fractional signed24 values, negative pitch selection, all640 ring
positions and valid distinct caller M0/M1 contexts. The runtime uses the
existing qualified ring owner; it does not create another transmit queue.
Native checks cover required sparse inputs, wrap, copies, pending context,
capacity rollback and zero allocations.

An earlier test initialized M0 with arbitrary reserved modifier patterns and
produced original-emulator setup diagnostics. Its exact results are retained
but do not qualify the component. The corrected cohort selects valid caller
modes; P523B9 replaces M0 before addressing and restores actual M1 afterward.
The runner now explicitly rejects those setup diagnostics.

P52CAD is a larger router: it can transpose/track notes, send this protocol,
mirror an internal event through P5231D and route through retained part tables.
This send component does not claim that complete router or ordinary playback.
