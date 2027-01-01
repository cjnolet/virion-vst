# Native TI2 MIDI Note Off ownership

`canonical_midi_part_release::process` follows P53548 through part selection,
the release velocity latch, and the original key-mode selection. Ordinary
releases use the existing P53569 queue and physical voice owner. Held-key
releases use the original cursor and compaction rules. Removing the newest
held key restores the previous pitch and velocity through P5348D, reusing the
same complete source and register owner as a retained Note On.

`PartNoteCalls` joins the release owner to mirrored MIDI with the original
return stack and loop address. It also handles a zero-velocity P53337 tail
through the same release owner. The [ARP key owner](ti2-native-arpeggiator-keys.md)
handles the original P51768 continuation. Active Atomizer P5EFA0 remains a
separate terminal and preserves incoming registers and pending RAM when reached.
The tested lifecycle operates on the native part, physical slots and work
records before output scheduling. Direct-program MIDI and plugin playback need
their own joins.

Run `research/check_canonical_midi_router.py --note-release` with the pinned
DSP Lab environment, provenance-verified debugger-off interpreter build, and
private original resources. Supply `--firmware`, `--original-source`,
`--original-build` and a fresh private `--output`. Add `--ubsan` for the
undefined-behavior checks. Each release follows its actual native and original
Note On admission. The reference compares represented registers and independent
P/X/Y words, including the original held-note and physical state boundaries.

The O2 and UBSan receipts `private/canonical-note-release-o2-01.json` and
`private/canonical-note-release-ubsan-01.json` each matched 56 complete
represented register returns and 58,720,144 independent RAM words. They cover
14 velocity-zero events, eight mirrored releases, seven held-key restorations,
six compactions, one strided queue enqueue, and 42 physical release scans. The
active Atomizer case checked rollback and its unmatched-owner counterpart ran
through the unmodified original release interpreter. Both runs also passed
all 72 prior Note On cases.

## Release consumption on retained voices

Run the same comparison with `--release-service` to continue each Note Off
case through two P53632 visits. The reference calls the original release
service using the same physical, expanded and work records that its MIDI
handlers published. The native side uses its own published RAM and carries the
returned register values between both visits. Only the reference caller's
scratch JSR changes. No work state or pending marker is seeded between Note
Off and release consumption.

The comparison checks the original P53045 queue and P5651D decrement visits
against native counts, then compares the returned registers and physical RAM
after each visit. This joins note lifecycle state through release accounting.
Audio rendering and host callback scheduling still need a continuous owner.

O2 and UBSan each matched 112 retained returns, including 58 phase-history
queue visits and 58 work count decrements. Each run compared 117,440,288
physical RAM words with zero differences and reported zero emulator faults
with genuine MMU mapping. The first sandboxed diagnostic matched the RAM
but could not initialize MMU backing, so it was excluded. The private run
receipts are `note-release-service-o2-01.json` for that first attempt,
`note-release-service-o2-02.json`, and `note-release-service-ubsan-01.json`.
