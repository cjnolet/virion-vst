# Native TI2 arpeggiator key input

`canonical_arpeggiator_keys::process` follows the genuine P516A4 Note On and
P51768 release entries. P51759 is the immediate word of the P51758 comparison;
the song-phase branch reaches the original selector via P5175B.

The key owner retains the original X/Y key list, hold/sustain state, playback
cursor, and phase words. It uses the existing canonical note-coordinate,
selection, compaction, performance and pattern compiler operations. Matrix mode
follows the actual P53372/P5355F continuations. When the original input path
emits a regular or legato note, the lifecycle calls the corresponding
firmware-derived voice owner with the actual nested return stack and loop
address. The joined mirrored MIDI policy is
`canonical_midi_part_release::PartNoteCalls`.

Run `research/check_canonical_midi_router.py --arp-input` using the pinned DSP
Lab environment and the provenance-verified debugger-off original interpreter.
Supply `--firmware`, `--original-source`, `--original-build` and a fresh private
`--output`. `--ubsan` enables undefined-behavior checks. The probe preserves the
ordinary Note On and Note Off cohorts and adds the seven ARP mode selectors
with actual empty, populated, and full key tables, hold/sustain states, and
direct, mirrored and forced-channel MIDI routes.

The O2 and UBSan runs each matched 112 complete represented register returns
and 117,440,288 independent RAM words. The original ran 16 mirrored ARP events,
eight Matrix Note On tails, eight Matrix Note Off tails, seven pattern
compiles, 24 latch cleanup calls, and 12 non-Matrix ordinary note callbacks.
Both runs also passed all 72 ordinary Note On and 56 Note Off events. The
source hashes were stable, the interpreter reported no faults, and the test
workspaces were removed. The private receipts are
`private/canonical-arp-input-o2-01.json` and
`private/canonical-arp-input-ubsan-01.json`.

## Scheduled notes

The retained program service at P560A6 accepts the live return stack and
loop address. Global frame preparation forwards its P56330 return and current
loop address. The ordinary pulse tail preserves the P560D5 service return.
Chord callbacks also carry the P51554 return from P51553. Both use
`canonical_midi_part_release::KeyVoiceCalls` for the same native physical and
legato voice handling as MIDI key input. The program service rejects a voice
call without its context and leaves registers, the write journal and callback
state intact.

Run `research/check_canonical_midi_router.py --arp-scheduled` with the same
inputs. The probe executes the original P5632E call and stops at P56330.
It advances the transport clock over six frames for each of 21 retained ARP
inputs, then releases the held key. O2 and UBSan each matched 126 frames,
121 pulses, 36 note callbacks, 36 releases and 132,120,324 RAM words. Both compared all
represented callback-entry registers, the original stack and loop address.
The callbacks include 22 chord notes and eight legato entries. An earlier
run passed the arithmetic comparisons but failed the genuine-MMU gate
because the sandbox denied shared memory. Both qualified runs used genuine
MMU mapping, reported no emulator faults and removed their test workspaces.
Their private receipts are `private/canonical-arp-scheduled-o2-02.json` and
`private/canonical-arp-scheduled-ubsan-01.json`.

The existing original ARP and global-frame compatibility checks also passed
after the context change. They matched 2,640 ARP visits and 1,584 global frame
visits, respectively. The native controls passed their rollback and
zero-allocation checks. The private compatibility receipts are
`private/canonical-arp-context-compat-o2-02.json` and
`private/canonical-arp-global-context-o2-01.json`.

The scheduled comparison stops before per-note audio rendering. Host
playback, active Atomizer, and direct-program MIDI remain open.
