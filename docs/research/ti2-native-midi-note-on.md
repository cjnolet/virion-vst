# Native TI2 MIDI Note On ownership

The native part reader follows P53337 and P5334E using the selected part's
original X/Y words. Its continuation distinguishes ordinary physical notes,
held keys, arpeggiator entry, release, and active Atomizer. An unmatched
Atomizer owner returns through the observed original branch.

`canonical_midi_voice_onset::process` carries the original R/M/N, data and
accumulator registers through admitted physical slots, work allocation,
phase history, and the full P564CB source initializer. Physical exhaustion
consumes the original nested return word at P1A2. The outer note transaction
forwards staged writes to receiver calls and publishes only after acceptance.

The context-aware MIDI router forwards the original software return frames and
loop address. Its P53337 policy can run the full mirrored Note On ownership.
The companion [Note Off owner](ti2-native-midi-note-release.md) joins ordinary
and held-key release, and [ARP key input](ti2-native-arpeggiator-keys.md) joins
arpeggiated note input and release. Direct-program MIDI, scheduled ARP playback
integration and active Atomizer remain open. These checks establish native
state transitions before per-note audio rendering and plugin callback scheduling.

## Verification

Run `research/check_canonical_midi_router.py --note-on` for the dispatch
frontier and `--note-voice` for the admitted voice and router comparison. Use
the pinned DSP Lab environment and the provenance-verified debugger-off
interpreter build. Supply `--firmware`, `--original-source`, `--original-build`
and a fresh private `--output`. Add `--ubsan` to validate undefined-behavior
checks. The original branches use genuine MMU memory mapping. Reference
firmware, resource files and raw diagnostic register captures remain private.

Earlier frontend O2 and UBSan checks compared 288 original dispatches and
301,999,120 represented register, stack and independent memory values in each
run. The native voice probe also checks rollback after missing input, exhausted
journal capacity and a missing source dependency after provisional allocation.
Its positive fixtures span attached physical voices, phase-cache hits and
misses, authored and generated phase, C79 matrix on/off, immediate, delayed and
pending work placement, and physical exhaustion. The router fixtures use the
real P5231D part table walk and forced-channel branch with the original P56061
return frame.

The first mirrored O2 and UBSan C++ runs matched all 56 complete returns and
58,720,144 RAM words, including eight mirrored routes. The driver rejected the
receipts because the repository Makefile changed during compilation. The probe
runs its own explicit compiler command, so the Makefile was removed from that
guard. Frozen compiled source, all compiled headers, the original interpreter
closure and extracted input/resource hashes remain recorded.

The qualified O2 and UBSan receipts `private/canonical-note-router-legato-o2-02.json`
and `private/canonical-note-router-legato-ubsan-01.json` each matched 72 complete
represented register returns and 75,497,328 independent RAM words. The original
executed 100 P564CB initializers in the 56 initial note cases. For each of the 16
second held notes, the original called the retained P564B4 initializer once per
previously admitted voice. The probe also checked 360 inner callback returns
and 124 physical-admission boundaries, including 24 original exhaustion
branches. The legacy MIDI router unit suite still passes its zero-allocation
and transactional rollback checks.
