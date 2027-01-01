# Native canonical queued MIDI router

`ti2_canonical_midi_router.hpp` reconstructs P52CAD's queued MIDI routing in
native C++. It composes the existing held-note transpose and protocol-output
owners, the P5231D mirror, P54FA5 incoming-message selection, P54F3C program
fan-out and P5605B retained-part continuation. Loaded descriptor aliases,
mutable cursors, channel/range/transpose checks, sustain filtering, zero-velocity
Note On selection, M6 save/restore and canonical scratch use the executing
bank and the same provisional journal. No firmware instructions execute here.

The caller supplies the actual canonical registers, pending serial-control word,
read policy, indirect-handler policy and visit budget. M0/M1/M4 must have linear
low16 modifiers; the mirror's debug guard additionally requires M0=FFFFFF.
Incoming B has an actual signed24 status with zero fractional word. M2 and M6
are preserved or consumed by their original operations. A visit budget is a
failure bound, not a substitute scheduler: exhaustion rolls back the visit.

The indirect-handler policy executes the actual selected R5 message handler or
R2 part/note handler against this journal. There is no default successful stub.
It must own mutable pending state by value and obey the documented register and
allocation contract. Failed memory, downstream, capacity, addressing and budget
checks preserve caller words, registers, serial-control and policy state.

The reference cohort executes the actual router, mirror, descriptor traversal,
held-note operation and all four protocol sends. Only the terminal indirect
message and part handlers use explicit observation cuts with identical native
and original effects. The 4,096 scenarios cover the seven channel-message
classes 80–E0, fresh/retained parts, low/external identities, shadow descriptor
aliases, transpose/range/sustain, zero velocity, early stop, redirected cursors
and supported caller modifier contexts. System-message transport is outside
this cohort. These checks do not qualify the terminal handlers' DSP behavior.

Optimized and UBSan runs each pass 379,299 exact word/register/peripheral
checks, 12,119 protocol sends and 9,892 observed handler visits. Native contracts
check provisional forwarding, wrap, atomic failure/retry, copy independence,
invalid inputs, missing words, budget/capacity rejection and zero allocations.
The [validation receipt](../validation/ti2-canonical-midi-router.json) retains
source hashes, failed attempts and the full native regression result.

This supplies a missing native routing composition. **Normal playback has not
been switched to a complete canonical renderer, and all fallback removal is
not complete.** The automatic executing caller must provide the real terminal
handler return contexts and join cold program/graph construction, source/cache
service, voice/control timing and effects/output ownership. Existing component
owners often promise only selected returned registers; treating the remaining
returns as unchanged or inventing their values would create another fallback.
The remaining boundaries are tracked in the
[fallback-removal checkpoint](ti2-no-fallback-removal.md#remaining-work-for-the-requested-target).


## Built-in part-note targets

The [native incoming-note integration](ti2-native-note-input.md) supersedes the
external-policy requirement for the two part-note targets 53337/53548. The
router now invokes their maintained native bodies internally, including actual
special-keyboard, arpeggiator, physical onset and retained release processing.
A native failure rolls back; the external policy cannot replace these bodies.
The original 4,096-scene observation-cut cohort remains a routing compatibility
check. A separate unmodified-handler cohort checks the built-in native notes,
actual caller SSH/LA, multiple parts, loaded-program swaps and echo results.
Program-note 547DA/5483D and other indirect handlers still require explicit
policies. The caller owns actual C2 and publishes its returned value alongside
the journal. This does not activate the complete ordinary streaming engine.
