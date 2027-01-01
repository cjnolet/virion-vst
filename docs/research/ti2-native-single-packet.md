# Native TI2 Single-preset host packet

The P52275 host queue reads three bytes per 24-bit word. The original TI2
descriptor tables handle the `F4 75 55` header, the `10` Single selector, the
part number and the zero padding byte. The normal part route looks up one of
the 16 boot-installed part bindings. The special `40` part byte first replays
the existing edit-buffer control records. Each route uses the current host
control register and the original parser state.

P52692 stores 512 incoming preset bytes at a two-word stride. The following
byte enters P561AA, which selects the bound part and invokes the existing
program lifecycle before replaying the decoded controls. The input collector
and the preset's authored waveform, table and other controls are separate
stages.

The original caller return stack and loop address are optional arguments to
the P52275 frame service. The packed-byte calls and selected Single-preset
handlers add their own original return frames. The
`canonical_single_packet::Calls` policy passes this context to the native
program lifecycle at P541FE. The final packet byte supplies P561BB, P522AD
and P5229F above the entry stack. The lifecycle's P561EC copies those actual
words to the original stack storage before rebuilding the part. The following
P51DC5 matrix reset clears the global input rows and rebuilds the selected
part's matrix records. Unavailable callbacks reject the packet
transaction and preserve the caller's registers and journal.

Version 12 and later follow the original short path at P52742. It clears the
second packet field and takes one of the two real host acknowledgement
paths. P529ED can queue the short three-byte acknowledgement. With an upgrade
reply pending, P529CD packs the current 512-byte image into the transmit
ring. Both update the actual host control bit.

Run `research/check_canonical_global_frame.py --force-interpreter --host-packet`
with the authenticated firmware, the matching debugger-off
original source/build and a fresh private output path. Add `--ubsan` for the
sanitized check. The reference executes the original P52275 at each packed
word using genuine MMU memory. It reconstructs the whole RAM view before
each unsupported callback, including writes provisionally performed by that
word. Firmware and captures remain private.

The descriptor and collection checks cover valid and invalid `75` / `55`
selectors, busy and blocked intake, host-queue wraparound, the forced edit
buffer's actual first catalog entry, a catalog sentinel, and four 512-byte
Single bodies on ordinary parts. The payload bodies are synthetic parser
fixtures. The original uses its genuine descriptor and program tables.
Optimized and UBSan execution each matched 696 committed packed words,
2,040 committed body bytes and eight provisionally compared body bytes.
Both matched three program lifecycle and matrix initializations, two
current-format acknowledgements and 13,631,462 RAM words, with zero error.
The separate full-length replay fixture uses 512 literal return callbacks
and tests the 513th terminating record. Both the original callback-entry
stack and loop address are checked. Missing-stack calls leave the transaction
unpublished. The existing source-clock check also matched 288 frames.

The private final receipts are `private/canonical-single-host-catalog-o2-01.json`
and `private/canonical-single-host-catalog-ubsan-01.json`. Both builds report
genuine MMU mapping and remove their workspaces.

An initial comparison cleared the interpreter's memory guard words while
resetting the fixture. Another attempted activation before binding the chosen
part slot, so the original tried to read an invalid address. The corrected
fixture preserves the original memory guard words and supplies boot-time
part/descriptor bindings before feeding the packet.

## Authored version-12 replay

The packet policy forwards every catalog receiver to its registered native
owner with that call's original return stack and loop address. It also
invokes the existing P5191F user-pattern compiler when the original Single
loader requests it. A rejected receiver leaves the pending packet
unpublished.

Use `--host-packet-bank presets/ti-edm/EDM-Soundbank-1.mid`
with `--host-packet-program 8 --host-packet-program 106` to reproduce the
authored Elevate and Cream comparisons. Elevate uses two Classic generators.
Cream uses Wavetable and Classic. The driver validates the original SysEx
checksums and retains the bank and payload hashes. `--host-packet-controls`
runs the synthetic parser and lifecycle controls from the same build.

Both presets passed optimized and UBSan comparisons. Each executed
173 packed words, all 512 receivers, program lifecycle and the final
user-pattern compiler. Each witnessed
514 original calls and matched their entry and return registers, return
stack, loop address and pending writes. Each final RAM image matched
1,048,574 words. The first pilot reached the end of receiver replay before
reporting the missing P5191F binding. Adding the existing compiler closed
that gap. The synthetic parser and lifecycle controls also passed in the
same UBSan build. The final results are retained in
`private/canonical-single-authored-v12-o2-03.json` and
`private/canonical-single-authored-v12-with-controls-ubsan-01.json`.

## Forced edit-buffer replay

Add `--host-packet-forced` to send the authored Single to the original
`40` edit-buffer target. The installed system receiver owner processes the
header's 15 default records, then the frame service supplies the original
return frames to the key reset and program reset owners. The body follows
the same version-12 receiver replay as an ordinary part.

The synchronized comparison covers the header and the last packed word
separately. It checks the entry and return registers, original return stack,
loop address, and provisional writes at each callback. It then compares the
final RAM image. The part-0 setup includes the inactive physical slot and
the descriptor bindings normally prepared before a Single is received.

Elevate and Cream both matched 173 packed words, all 512 authored receiver
calls, 15 default records and three reset calls in O2 and UBSan runs. Each
matched 533 callback boundaries and 1,048,574 final RAM words exactly. The
same builds passed the synthetic controls. A separate O2 ordinary-part
rerun matched all 514 callback boundaries and final RAM for each preset,
and passed the synthetic controls again.

The final private receipts are
`private/canonical-single-forced-v12-with-controls-o2-03.json`,
`private/canonical-single-forced-v12-with-controls-ubsan-03.json` and
`private/canonical-single-ordinary-v12-with-controls-o2-03.json`. All
record genuine MMU mapping, zero emulator faults, stable hashes and
verified workspace removal. The prior `-02.json` runs stopped at synthetic
scene 0 after the macOS sandbox denied `shm_open`; the final runs used
the same source and tests with the required shared-memory access.

## Older Single migration

P52742 advances the incoming image through the original ordered version
thresholds up to version 12. The native packet applies each applicable
conversion in the same journal as the current receiver replay. The oldest
stages initialize fields added by newer versions and convert the old
Chorus feedback coordinate and Soft Knob destinations. The version-8 stage
moves the old reverb settings into their new block for its supported modes.
The other modes initialize that block, with higher modes also recoded.
Versions 9 through 12 normalize the later
selectors, copy the retained legacy fields, and initialize the additional
envelopes.

Migrated Singles use the full-image P529CD reply. Its packed data includes
the retained second header field, which P52742 clears only after the reply
has been queued. Version-12 Singles clear that field before deciding
which acknowledgement to send.

Without an override, the comparison uses the exact checksum-verified
payload from the selected bank. For older thresholds with no original
presets in the fixture set, `--host-packet-version N` takes a verified
version-12 Single and changes only byte 0. Repeat the option to test
multiple versions against the same source. The report has the authored
source version and the tested fixture version. The harness checks the
expected firmware upgrade entries, one P529CD reply for a migrated
payload, the receiver/register/stack comparisons and the complete final
RAM image including the TX queue.

The optimized pilot covered twelve byte-0-only fixtures from Elevate and
Cream. The final cohort passed 65 ordinary-part O2 cases and 52 forced
edit-buffer UBSan cases across every version from 0 through 12. The
ordinary cohort used bank 1 indices 8, 75, 83, 103 and 106. The forced
cohort used the same set except index 83. Yesman exercises the high-mode
recode and Callip exercises the old reverb transfer. The A/B fixtures for
older thresholds are version-byte interventions on authored presets.

The unchanged authored cohort passed another nine cases per route. It
used bank 2 indices 0, 1, 4, 5, 10, 11, 17, 20 and 55, covering original
versions 9, 10, 11 and 12. All 135 final cases matched all 512 receivers,
70,545 callback boundaries in total and 1,048,574 final RAM words per
case. Three final builds also ran the synthetic parser controls, including
the legacy P529CD reply. The runs used genuine MMU mapping, with zero
emulator faults and verified scratch removal.

The four final receipts are `private/canonical-single-legacy-derived-ordinary-o2-01.json`,
`private/canonical-single-legacy-derived-forced-ubsan-01.json`,
`private/canonical-single-legacy-actual-ordinary-o2-01.json` and
`private/canonical-single-legacy-actual-forced-ubsan-01.json`. The pilot
receipt is `private/canonical-single-legacy-pilot-o2-01.json`.

These checks cover the native packet path. Playback through the plugin
wrappers is a separate integration.
