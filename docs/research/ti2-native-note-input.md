# Native TI2 incoming note and MIDI part routing

The incoming 53337/53548 note frontends now compose native physical onset,
retained note release, arpeggiator key input, special-keyboard controls and
actual part/program selection. The canonical MIDI router invokes these two
part-note targets directly. An accepting external policy cannot replace them,
including after a native processing failure. Other indirect program/controller
handlers remain explicit native policies; this does not complete the ordinary
streaming engine or remove its remaining synthesis/effect approximations.

## Native bodies and state

`ti2_canonical_arpeggiator_input.hpp` supplies 516A4/516AE note input,
51772 key release, 5179C hold, 517A6 latched-key release and 517BC held-key
cleanup. It preserves real key capacity, duplicate matching, release-bit
ownership, key counts, first-key and continuing-key paths, musical-clock
arithmetic, pattern compilation and native physical onset. It reuses the
maintained arpeggiator, source initialization and receiver owners.

`ti2_canonical_special_keyboard.hpp` supplies 5EF93/5EFA0 and the 5F00E/5F071
reset/flag bodies. It retains selected-program eligibility, actual transport
keys, divided period selection, the native P12D exponential/table owner,
activation/release words and the original pair-of-key flag logic. It invokes
the existing native transport owner and reuses the full-register boot rate
curve; it does not synthesize a successful special-keyboard callback.

`ti2_canonical_note_input.hpp` supplies the complete represented 53337/53548
frontends, 5351A retained-stack release and 51768 arpeggiator release wrapper.
It preserves velocity-zero note-on conversion, actual enabled/type/program
inhibition guards, special processing before the following guard, original
normal/wrapped/single-pitch range comparisons and the real P1A2 caller skip.
Rejected ranges retain B=5336D from the real pop-SSH/RTS path. Retained top-key
release resumes the preceding pitch/velocity through native legato; middle
removal shifts the actual stack and last-key removal reaches queued release.

All owners use the same actual canonical RAM and provisional ordered journal.
Registers/results publish together on success. Native source, peripheral,
context, capacity, budget or input errors roll back the entire transaction.
Processing allocates no memory. Original silent, full-key or disabled branches
remain original guards, not replacement success paths.

## MIDI composition and API

The existing `midi_router::process` API appends optional actual ReturnStack,
loop address and an independent native-note visit budget. Existing arguments
remain valid. Its State appends native note observations and latest entry
context; the existing transmitControl remains the caller's actual C2 word and
returned formatter-control result. Missing C2 is never replaced with zero.
The caller must publish that explicit result with its other peripheral state.

The router carries real return frames 56061, 56078 and 52D38 into part notes.
Program message fan-out retains its real 52325/54FC4/54F4C call boundaries.
Tail calls add no invented frame. Descriptor and note-loop budgets are distinct
and do not represent elapsed CPU time. Copied status and serial/timer/IRQ
scheduling remain with their actual composing owner.

`Engine::processTI2CanonicalMidi` exposes this composition using caller-owned
RAM, journal, registers, transmit-control state and actual context. This endpoint
does not manufacture startup, a serial interrupt or an ordinary playback epoch.

## Reference scope

The original comparisons use authenticated unmodified FORCE_INTERPRETER/MMU
execution, independent retained native RAM, complete represented R/N/M/data/
accumulator values and actual stack/loop boundaries. Processing code and
original handlers are not patched or replaced by successful note probes.

The special-keyboard cohort covers 1,024 scenes and 3,072 visits, with
3,221,308,416 exact checks, 480 exponential calls, 48 divided-period calls,
both transport key transitions, 443 resets and 396 key-flag calls.

The arpeggiator-input cohort covers 896 scenes and 2,688 visits. It observes
151 onsets, 182 allocations, 266 initializations, 76 full-key guards,
88 first-key paths, 344 latch marks, 530 latch releases, 65 held clears and
23 compile calls. All 2,818,634,152 checked values match exactly.

The full frontend cohort covers 1,344 scenes and 4,032 visits. It observes
343 source allocations/initializations, 137 actual range rejections,
793 special calls, 102 exponential calls, 128 retained-top paths,
4,011 middle-copy visits and 537 last/empty-stack paths. Required independent
controls include accepted and rejected normal, wrapped and singleton ranges,
including fractional boundary words and distinct retained velocities.
All 4,227,951,168 checked values match exactly.

The MIDI part-note cohort covers 512 scenes and 1,536 visits, with
2,345 built-in part-note calls, 492 allocations/initializations and 84 echoes.
All three latest caller-context forms and nested onset contexts have independent
readonly original SSH/LA witnesses. It checks 1,610,655,468 values exactly,
including multiple parts and loaded-program swaps; no part-note call reaches
the external policy. Its real-C2 profile publishes the explicit returned
formatter-control word. DMA-active cases are rejected by this fixture rather
than treated as qualified. Non-part program-note targets 547DA/5483D are not
qualified by this part-class cohort.

Arpeggiator-input and frontend CPU fixtures use PeripheralsNop and observe
ordered DMA commands where present; they do not qualify real DMA lifecycle.
The MIDI profile requires its declared inactive-DMA state and qualifies C2
word results, not complete serial/timer/IRQ timing. The known real-DMA parent
instruction-epoch gap remains open. These are component/reference claims,
not full-preset sonic, ARM/device or CPU-performance qualification.

A contract-fixture defect is retained explicitly: three external-Y setup words
were initially written into the internal-Y vector. Those native contract
receipts are superseded. All pending vector fixtures now use the correct X
alias and bounds-checked access. Corrected ASan/UBSan contracts pass, including
literal key/stack/source/control results, zero allocations, real context
propagation and complete late rollback. Canonical-memory original comparisons
were unaffected by that fixture defect.


## Combined checks

The full `make -j4 all test` gate passes with 314 fresh compiler invocations
and stable source hashes. The actual MPC SDK native build/load/MIDI/state
check passes 19 checks with no warnings or failures. Matrix-clear and browser
snapshot/recall adapter checks also pass. The SDK uses disposable generated
resources, whose hashes remain stable across host execution; nothing is
installed. These functional host checks do not qualify TI2 sound parity or
hardware performance. Both owned workspaces and the temporary root build
symlink are removed.

The [scalar validation](../validation/ti2-native-note-input.json) records the
fresh optimized and sanitizer component comparisons, affected controller/router
regressions, legacy router ABI compatibility, combined native/SDK outcomes and
retained failed or superseded fixtures. The legacy router observation-cut
fixture qualifies compatibility only; the new part-note cohort executes the
original note handlers without terminal-handler replacements.


The maintained MIDI checker initially omitted its standalone Engine-contract
commands while still running the original/native comparison executable. That
omission is corrected. Both optimized and ASan/UBSan comparisons and actual
Engine contracts were rerun successfully; the earlier receipts are retained
as superseded contract evidence. Nineteen superseded private prototype and
contract sources are removed after retaining hashes and a reconstruction
patch; maintained implementations and active follow-on candidates remain.


After integrating main's `3815817c` Init-startup/deferred-display change, all
affected preset-order, browser, user-patch, header and factory adapter checks
and the actual SDK native host gate were repeated successfully. The 314-target
full native gate precedes that UI merge; shared DSP headers did not change. A stale legacy OSC3 readout from Init was
then independently reproduced and corrected by updating derived readouts/shared
handles when backing level/modulation activates OSC3. The native route remains
legacy. The focused regression checks native patch recall, zero allocations
and explicit Off/Slave/Classic null controls; the same-source/resource/seed SDK replay passes 19 checks. The preceding run
retains two asynchronous visual display mismatches (Active Global Effects and
the wave2 endpoint), despite a byte-identical re-saved chunk. No comparisons,
thresholds, exclusions or seeds were changed. Live-display timing remains a
qualification limit; a passing replay does not erase that failure.
The compact host and browser-recall tests use actual open/stage/confirm input.
The legacy direct-row/header fixture runs under its full-parameter profile:
compact shared row handles correctly reject taps outside the browser. The
initial wrong-profile failure and its read-only diagnostic are retained; no
production behavior or assertion was changed to make that fixture pass.
