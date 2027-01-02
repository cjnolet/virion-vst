# Native TI2 source-clock and MIDI frame

`ti2_canonical_source_midi_frame.hpp` joins the actual P53840..P5384B
source-clock prefix to the native retained P53C6F queue. Queued notes,
controllers, pressure, bend, program messages and protocol reset use the
existing native owners. Known MIDI targets cannot escape to an accepting
external policy. This is a callable native frame boundary; ordinary desktop
and MPC rendering still require the remaining continuous runtime integration.

The prefix executes P5F236, P53105, P53C6F, P5586E, P529FD and PD8F in original
order. The queue receives the actual P53846 return above the supplied frame
stack. Its embedded MIDI retains P53E0F and the reached handler's own return
words. The shared Y4A/Y4B phase pair enters the same ordered journal as queue
and controller writes. No host sample cursor or independent random seed
replaces that state.

## Ownership and global-frame handoff

The caller supplies the real X/Y RAM view, separate P view, queue State with
the actual C2 peripheral value, write journal, caller stack and loop address.
Missing dependencies reject the transaction. Unknown indirect targets retain
the explicit value-policy interface; there is no fabricated successful call,
substitute note or guessed peripheral state.

The MIDI-aware `canonical_pre_serial_frame::prepare` overload feeds those
registers and provisional writes directly into P5630A. It supplies the actual
P5384D return from the P5384B JSR and stops at P5633F, before the pending serial
call. Engine exposes the same composition:

```cpp
auto result = engine.prepareTI2CanonicalMidiFrame(
    state, read, program, writes, globalPolicies, midiPolicy, queueResult,
    actualFrameStack, actualLoopAddress, globalBudgets, sourceBudgets);
```

Registers, C2, both policy values, queue observations and the journal commit
together after complete success. A late global failure discards the preceding
phase, queue and controller work. Supply distinct mutable policy objects and
serialize access to the retained State and journal. Callbacks may stage writes
and update their copied values. Mutating captured external state or publishing
immediately violates the contract. Processing allocates no host memory. The
existing ordered journal capacity is unchanged; exhaustion rejects the complete
transaction.

The older register-only pre-serial API remains available. The new overload
requires explicit queue/peripheral ownership and does not reinterpret missing
C2 as zero. Neither API advances an instruction clock, admits an IRQ or
completes serial output. Full SR/SSL and peripheral scheduling remain with the
enclosing runtime. External input and service bodies beyond the declared
native boundaries still reject.

## Comparison cohorts

Both the private recovery candidate and the maintained integration pass the
following separate original/native cohorts in optimized and ASan/UBSan builds.
Each compares independent retained
physical memory and all represented registers exactly, with maximum error
zero. Overlapping cohorts are not added together.

| Cohort | Scenes | Visits per build | Exact checks per build |
| --- | ---: | ---: | ---: |
| Active retained notes and mixed packets through P5384B | 67 | 201 | 210,769,779 |
| Active queued controllers through P5384B | 115 | 345 | 361,769,760 |
| Source prefix and global frame through P5633F | 132 | 396 | 415,247,580 |

The note cohort samples the preceding 2,048-scene parent recipe with stride31.
It observes 274 note calls, 45 physical allocations and initializations, 124
program-note calls, 18 program creates and three echoes per build. The
controller cohort samples queued scenarios with stride7 and observes 24
Saturation calls, 12 Hold calls, 333 controller calls and 69 protocol resets.
Both use explicit quiet input/tempo contexts and require the reached P53846
caller frames. Their preceding complete component cohorts remain separate
regressions.

The global cohort retains the preceding 132-scene joined-clock recipe. It
observes all 396 original phase pairs, 44 receive visits, 82 transmit visits,
2,044 control callbacks, 99 selected-program and arpeggiator visits, 33 pending
releases and 3,168 reset messages. Its queue is idle; active queued notes and
controllers are qualified by the two distinct prefix cohorts above. Its
largest journal contains 6,961 writes.

The maintained driver extends `research/check_canonical_global_frame.py` with
`--source-midi-frame`, `--source-midi-controls` and `--joined-midi-clock`.
Use the authenticated local firmware and provenance-verified interpreter
archives, `--force-interpreter`, a fresh `--output`, and optionally
`--ubsan --asan`. The original runs require genuine MMU memory. DSP Lab owns
the disposable frozen source/build/seed workspaces and removes them when each
run finishes.

The maintained global-frame contract exercises the actual Engine API with an
active queued controller, explicit C2, actual P53846/P5384D stacks, late global
failure rollback and zero allocations. The older register-only pre-serial
contract also passes ASan/UBSan with the new headers. The preceding complete
342-target native gate remains a separate baseline; adding registered targets
does not establish a completed full gate on the merged source.

The native MPC wrapper regression also passes all commands, including 49 skin
checks and the actual bundle's 19 host checks. All 2,184 parameters restore and
the 84,321-byte chunk re-saves identically. Six empty-name warnings remain.
The [scalar validation](../validation/ti2-native-source-midi-frame.json) retains
the private and maintained cohorts, setup failures, old-API regression and
verified removal of promoted private source copies with exact replay patches.

No complete ordinary-render, desktop/ARM/device, listening or CPU-performance
claim follows from these component checks. Hard4, Tape Delay, actual shared
peripheral epochs and the startup/cache/compiler/voice/output joins remain open.

## Main integration

The source integration preserves public main 3b1fa2e9's native Room/Feedback
repairs. The unsigned merge 7aea3946 passes all six frame comparisons again,
the register-only pre-serial ASan/UBSan regression, and all six optimized and
sanitized Room/Feedback/Send native runs. The reverb checks receive the actual
private effects/filter/envelope resources; their no-resource early returns
are not counted as qualification. Feedback 2 checks 1,536 admitted and 1,536
declined geometries, with 12,582,912 exact samples per build.

A fresh native MPC build and complete SDK run also pass on that combined
source, retaining 2,184 restored parameters, the identical 84,321-byte chunk,
and six empty-name warnings. The
[post-merge validation](../validation/ti2-native-source-midi-frame-main-merge.json)
records current source hashes and cleanup separately from the earlier component
checkpoint. The configured native target total is now 345; no completed full
345-target gate, ordinary-render activation or device qualification is claimed.
