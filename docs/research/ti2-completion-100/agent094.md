# Agent094: original Single arpeggiator sequencer

`ti2_arpeggiator.hpp` implements the supplied OS5.1.7 DSP sequencer, including
its original raw clock, pattern compiler, physical key list and ordered owner
requests. It does not use OsTIrus's host arpeggiator as its oracle. The existing
`arpeggiator.hpp` and `comparison/reference/arp_check.cpp` remain separate host
scheduler compatibility paths; this component does not establish their firmware
equivalence or automatically replace normal native playback.

The input baseline is staged tree `f7e5f5d02cd2ef26170707ce1b8925e3d1f8f0b1`.
The predecessor091 export was verified against SHA256
`3ee7343ede37f01845e9afd247ce189ee3acbfdc6dbb11bfc0a50bde9166b10c`
before resetting the owned slot. The native test also uses the parent's
`ti2_canonical_memory.hpp`; that existing parent-owned header is an explicit
dependency and is excluded from this investigator's export.

## Recovered behavior

The implementation covers P5148C's raw phase/pulse and retained lookahead,
P514FD's packed gate/rest consumption, P51585's six-word retrigger, transport
alignment P51597, P51569's octave/velocity production, the sorted, alternating,
As Played, random, chord and Matrix entry points, P516A4/P51768 key events,
sustain/hold and released-entry compaction, mode changes, user-pattern edits,
P5186A's compiler and live cursor reconstruction, P5191F's user conversion,
and P51974's empty-key reset.

The original list has sixteen physical entries. Keys retain their physical
insertion order and release flags; duplicate pitches are not reduced to a MIDI
bitset. Octave state is separate, and the raw receiver masks three bits. The
random mode advances the shared original X4C000/X4C001 generator twice rather
than creating a local seed. Matrix mode enters the ascending selector through
P51607 and writes Ypart9A without emitting sequenced voice requests; incoming
keys still take their original pass-through paths.

All63 factory-pattern pointers and actual events come from the caller's private
canonical image. User length and event construction follow actual X47E4F and
interleaved X47E51 data. No factory pattern is generated or embedded. Each event
is compiled with original rounding to packed positive velocity/gate words and
negative rests. Live compilation preserves elapsed/cycle semantics and can
release a prior note and compact its released keys immediately. A positive
fractional velocity below one MIDI unit survives; only a nonpositive sum is
replaced by one Q16 unit. There is no integer MIDI127 clamp at this boundary.

Clock/service inputs are original Y35/Y36/Y37, retained part words, reciprocal,
epoch and lookahead target. Key starts additionally use Y53EB7/Y53EB8/Y53EC0
and X53EBA transport. There is no BPM-to-frame conversion, scheduling lead
constant, fitted offset or sample-rate compensation in this component. The
existing original musical-clock and outer service owners must provide these
words in the actual original order.

## Canonical consumer contract

The public entry is
`arpeggiator::process(Operation, Registers, read, consumer, Journal&, flags, output)`.
`Registers` contains actual part R1, actual part Y address R4, and raw signed24
Q16 pitch/velocity. `flags` supplies the raw input for compile/user/mode/hold/
sustain operations. `output` is optional and changes only on success. Read has
signature `optional<int32_t>(wave_cache::Space, unsigned address)`.

The journal is the existing DSP Lab fixed write journal with8192 entries and
the canonical physical key convention: on-chip X/Y remain distinct, external
RAM aliases. Original writes can initialize previously undefined destinations;
missing actual reads fail. The caller publishes the journal atomically using
the existing canonical-memory owner. No processor state, resource pointer,
callback or borrowed memory view survives the call. All processing allocates
zero memory.

`consumer(const Request&, const Read&, Journal&) -> bool` runs synchronously
inside the same transaction. It must read earlier staged stores before the
original image and stage its own original stores in the supplied journal. It
must return false for missing/unsupported owners. It must not publish, send MIDI
or mutate other retained state irreversibly before the outer transaction is
accepted. Any additional retained owner state needs an outer pending copy.
Failure preserves the incoming journal and optional register output. Consumers
can observe newly compiled patterns, current raw timestamps, saved X/Y1 and
X/Y3 register words, released entries and source updates immediately.

`Request` fields are `entry,part,partY,program,pitch,velocity,control`:

| Entry | Required original consumer and arguments |
| --- | --- |
| P5419E | Retire/update the actual program owner. `program` is actual callee R1 after096 executes P113/P24C selection, including loaded identity aliasing to X1F38; `part/partY` retain the actual part identity. It is not a note-off shortcut. |
| P53379 | Full ordinary note-on admission and physical/Unison allocation. `pitch/velocity` are original Y1/Y0, including fractional gate bits. |
| P5348D | Original legato/mono/retained physical-owner branch, with the same raw Y1/Y0 arguments. |
| P53569 | Original note release, consuming pitch Y1; release-velocity state remains X4923B's owner. Do not infer it from a new native MIDI note-off. |
| P535AF | `control` is A1: zero from empty arp service, the raw sustain value from Matrix sustain. Apply the original Xpart117/status scan. Y0/Y1 are not arguments to this endpoint. |
| P535F1 / P535F5 | Original mode-off cleanup/release paths. Mode-off includes actual note/key reset helpers; do not replace with native panic. |
| P53372 / P5355F | Direct key pass-through in Arp>Matrix mode. These include original timestamp and note admission/release behavior. |
| P523EB / P523ED | Conditional Arp Send, admitted only by actual X48113. Preserve original output-ring/peripheral ownership. P523ED clears Y0 before returning; the sequencer preserves that known register effect. |

P53379/P5348D still need their complete canonical physical-note, outer-Unison,
phase, source/compiler, admission and pending/retirement composition. Existing
component owners must be reused there. P5419E must run its actual program-state
and work-retirement branches. A consumer that forwards these requests to native
`Engine::startVoice` does not close these requirements. Parent investigator096
owns this downstream composition. Original global service/transport/bootstrap,
wrapper event ingress and ordinary renderer activation remain parent-owned.
No Engine/Patch/schema/parameter-ID change belongs to this export.

## Qualification and limits

The original checker runs actual supplied instructions in the OsTIrus
interpreter, requires genuine MMU setup and empty stderr, and compares exact
unfitted words and ordered endpoint requests. Its endpoint consumers are
observation cuts, not proof of downstream voice/audio execution. The cut at
P523ED models its known Y0 clear. All other sequencer instructions remain the
actual original image. This is not a full boot, MIDI-output hardware test,
complete audio renderer or MPC/device qualification.

The cohort includes all63 private factory patterns, user lengths1–32 with
leading/all rests and velocity/gate edits, all active modes, eight raw octave
states, physical-list order/release/hold, shared random state, raw signed-word
clock boundaries, reset/alignment and retained timelines. Retained timelines
interleave key on/off, live sustain/hold, pattern, clock, note length and swing
edits through negative/zero/positive transport. The native test uses the actual
parent canonical-memory owner and a synchronous endpoint recorder to check
publication, raw timestamp/velocity, missing-memory/consumer/capacity rollback,
copy isolation and zero processing allocations. It embeds only a synthetic
diagnostic pattern, not private factory data.

Earlier failures are retained privately. They include an initial C++ deduction
error; treating Matrix as a direction-dispatched mode; a synthetic clock outside
the actual clock table producing a zero-duration program; starting inside a
key-input routine without its original L3-save precondition; comparing unused
Y registers at the clear-notes boundary; omitted compaction after a live-compile
release; and clamping a positive fractional velocity. These were corrected in
code or the explicitly identified fixture/precondition, without offset fitting
or relaxed word equality.

Final optimized and UBSan runs each pass34,284,418 exact checks across40,802
scenarios; both native canonical-memory tests pass.

Final scalar receipts and replay/static recipes are private under
`private/ti2-completion-100/agent094/`. DSP Lab owns disposable seeds, binaries
and compiler outputs and removes them after every run. Firmware, raw patterns,
decoded disassembly and audio are not included in the export. Multi-mode and
external-input functions are outside this work.


##096 integration amendment

The096 integration adds explicit optional executing-register Context and mutable
synchronous Request outputs. Original selectors stage X54132/X54136 before
P5419E, and source/note consumers return actual Y1/Y0/program/context. The
user-pattern converter forwards its actual R3 cursor. P517A6's nonempty scan
also visits the end word: added retained low-bit cases exposed and corrected
the prior exclusive-end implementation. The historical094 cohort above had
that word's low bit clear.096 retains the discriminating failed receipt and
qualified correction; see [agent096](agent096.md) for final counts/contracts.
