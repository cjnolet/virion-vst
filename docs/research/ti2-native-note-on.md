# Native TI2 physical note preparation and onset

The native note-preparation and note-on owners recover the original phase-cache,
activation, work allocation, physical voice binding, fresh/paired onset, retained
legato update and deferred note packet algorithms. The arpeggiator invokes these
owners directly, replacing its external note-on/legato callbacks. Its legacy
Calls argument remains for source compatibility and is never invoked. Native
source initialization uses the existing receiver-service policy over the same
provisional memory epoch.

## API and ownership

`ti2_canonical_note_preparation.hpp` provides ten actual entry bodies. The
564B4 entry is explicitly named `retriggerPrefix564B4`: it ends at564CB and
reports that continuation instead of claiming a completed initializer or RTS.
The note-on owner composes that prefix with the complete native564CB initializer.
Preparation also retains newest-positive phase-cache selection, original RNG
miss handling, singleton/global activation resources, active/all-work links and
immediate, delayed and pending admission placements.

`ti2_canonical_note_on.hpp` provides eleven entries around53379 through53522
and53DE9. Callers supply the represented register State, actual RAM and ordered
writes, a value-owned native source policy, Statistics and optional actual
ReturnStack/loop context. Statistics report allocations, initializations,
queueing, allocation skips, continuation and the reached entry context. They
are observations of processing, not a substitute event stream.

Allocation exhaustion retains the actual P1A2 pop-SSH/RTS behavior. It does not
invent a free voice or steal. Single/paired callers consume their own original
skip boundaries, including first-only paired allocation. Direct fresh allocation
reports the actual outer continuation. A reached stack-dependent operation
without actual context fails atomically.

Arpeggiator processing accepts optional actual stack and loop context after its
existing visit-budget argument. Global-frame preparation supplies the real
56330 return frame; program iteration pushes560D5 and the chord-on loop pushes
51554. Service/pulse tail calls add no fictitious frames.

All processing remains native C++, uses the pinned DSP Lab arithmetic/AGU and
journal mechanisms, and allocates no memory. Registers, ordered writes,
value-owned policy and results commit together. Missing memory, unsupported
source processing, invalid inputs/context, insufficient capacity and exhausted
visit budgets preserve caller state. The visit budget is not CPU time.

## Reference scope and remaining integration

The preparation comparison covers640 scenes and1920 retained visits, with
2,013,317,760 exact physical-memory/represented-State checks and zero error.
Required positives include96 cache hits,96 misses,41 immediate placements,
108 delayed placements and427 pending placements. Native contracts cover literal
phase/RNG/activation/link/placement results, the explicit564CB frontier, late
rollback, capacity and zero allocations.

The expanded onset cohort covers1152 scenes and3456 retained visits. It observes
3342 allocations,4183 initializer entries,53 queued notes,168 exhaustion skips,
806 arpeggiator onset calls and336 ordered DMA command words. All806 handoffs
have independent stack/loop witnesses, including direct, program, chord and
program-to-chord cases, plus the unmodified5632E global call and its56330 return
frame. It checks3,623,960,384 represented-State/physical-memory
values with zero error and at most1344 staged writes.

The onset comparison uses authenticated, unmodified FORCE_INTERPRETER/MMU
firmware CPU execution with **PeripheralsNop**. It compares independent retained
RAM, represented registers, actual return/loop boundaries, independently
observed allocation/initialization/queue/skip counts and exact ordered DMA port
commands. This qualifies CPU bodies and their native joins; it does not qualify
real DMA/timer/IRQ execution or ordinary MIDI-to-output playback.

Earlier real-peripheral experiments exposed a material unfinished join. A DMA
command packet with destination80002/count14 reads back destination80017 and
later clears its enable bit after real transfer. The native resource-DMA owner
already models immediate fill, post-transfer destination and scheduled
completion, but requires the actual DCR-write instruction epoch. The parent
onset path does not yet supply complete instruction-boundary annotations or
shared peripheral preludes. Treating these commands as ordinary RAM, advancing
DMA at function return or fabricating an epoch would hide the gap.

Incoming MIDI/special-keyboard frontends, retained continuous startup/runtime,
ordinary source/effect replacements and full-preset/host/rate/hardware fidelity
remain open. This change must not be described as a fallback-free engine.

The maintained drivers are `research/check_canonical_note_preparation.py` and
`research/check_canonical_note_on.py`. Supply `--firmware`, `--original-source`,
`--original-build`, `--force-interpreter` and a fresh `--output`; use
`--ubsan --asan` for undefined-behavior checking plus native AddressSanitizer.
They authenticate firmware, original source/header/archive/build provenance
before and after execution and clean their DSP Lab scratch on success/failure.

Fresh optimized and sanitizer comparisons pass for preparation, onset,
arpeggiator (880 scenes) and global-frame preparation (528 scenes). The complete
native `make all test` gate passes with310 final binaries; its900-second outer
command timeout is retained as an interrupted run. The resumed gate verifies
305 existing binary hashes, compiles the remaining5 targets, freezes every
maintained header/test before and after, and runs the full test target. This is
not represented as a fresh single-command310-compiler build. The MPC SDK native
build/load/MIDI/state gate passes19 checks with0 warnings and0 failures. Both
managed workspaces, including the interrupted scratch, were removed. These
checks establish the stated component/compatibility scope, not CPU performance,
ARM/device, desktop VST3 or complete-preset sonic qualification. See the
[scalar validation](../validation/ti2-native-note-on.json).

Public main subsequently advanced with browser/matrix UI and adapter tests.
Those commits are integrated without DSP-header changes. The full native gate
above precedes that UI merge. A fresh final MPC SDK build/19-pass host gate and
the matrix-clear and browser-selection project-replay adapter checks pass on
the combined source. Their hashes, exact integration base and cleanup are
recorded separately in the scalar validation.
