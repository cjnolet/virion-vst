# Native TI2 global frame preparation

`canonical_global_frame::prepare` joins actual P5630A through the boundary at
P5633F, immediately **before** JSR5206D. `Engine::prepareTI2CanonicalGlobalFrame`
exposes the same native transaction to a retained runtime owner. This is a
prepared global-control boundary, not serial completion, a complete audio
frame, or ordinary `Engine::render` activation. Complete fallback removal
remains unfulfilled.

The recovered prefix computes the signed load coordinate, publishes the two
load words, initializes the actual sentinel, rotates both input-activity
histories and supplies the original smoothing shift. It then composes the
maintained native selected-program, arpeggiator/program iterator,
pending-release, guarded MIDI dump, input scratch, smoothing queue, reset,
filter-seed RNG, descriptor mixer, input conditioning and selected timing
owners in firmware order. No callee is replaced with a successful return.

## Ownership and API

```cpp
auto result = canonical_global_frame::prepare(
    registers, read, programRead, journal, dependencies,
    actualEntryStack, actualLoopAddress, budgets);
```

The registers use the existing signed24 data/signed56 accumulator State. RAM,
peripheral post-state, code and graphs belong to the caller's current canonical
memory epoch. The caller supplies actual entry SSH/LA. The join prepends the
original return PCs P5632E, P56330, P56338 and P5633B to context-aware callees.
Nested owners retain responsibility for their internal frames. Full SR and SSL
stay with the caller. The [scheduled arpeggiator check](ti2-native-arpeggiator-keys.md#scheduled-notes)
compares the note callbacks after the P5632E call.

`Dependencies<Graphs, Notes, Reset>` contains allocation-free value policies for
actual downstream work. Register changes, the ordered journal and all three
policy values commit together. Policies must stage their writes and keep their
mutations within their copied values. Captured external state, host MIDI
delivery or immediate memory publication would violate this contract. Unknown
work fails the transaction; there is no substitute graph, note or input PCM.

`Budgets` bounds arp iterations/callbacks, pending releases, MIDI-dump scanning
and reset messages. These are owner visit budgets, not instruction or CPU-cycle
counts. A failed result identifies the concrete owner/endpoint and retains its
status code. Diagnostic sub-owner counts on failure are provisional; none of
its stores or policy changes have committed. Success reports
`readyForSerial` and continuation5633F. It advances no timer, supplies no host
sample time and invents no serial status transition.

The journal remains the existing ordered capacity8192 `program_context::Journal`.
The maximum qualified combined frame uses6924 writes. Capacity failure remains
atomic; this implementation neither coalesces I/O nor silently enlarges the
hard-coded downstream MIDI journal ABI. Timer0 entries retain the selected
owner's **post-write physical state** semantics; they are not bus commands to
reapply.

## Original comparison

The maintained checker runs unmodified P5630A in the authenticated original
FORCE_INTERPRETER/MMU reference, stopping at actual PC5633F. The wrapper's
original5630A return remains on the hardware stack. It is not the5206D entry,
where another JSR would already have pushed56341. The comparison requires
SP/SC=1, actual SSH1EF2, preserved LA/LC and no pending interrupts, alongside
all represented R/N/M, data/accumulator registers and tracked physical memory.
Native and original memory remain independent through three retained visits.

The declared528-scene cohort covers four132-scene groups: input/timing,
selected-program/controls, reset replay, and program/arpeggiator plus physical
release and MIDI dump. The selected graph uses the actual E1E end node, rather
than an invented graph callback. Arp mode51607 suppresses external note-on
work. Native reset dependencies execute real mirror, controller, key and
lifecycle owners. This cohort does not qualify arbitrary external note/voice
callbacks, reset mode5 recompilation or complete graph activation.

Each final build requires:

- 1584 retained visits and1660988736 exact checks, maximum error0.
- 8384 control callbacks,396 selected-program calls,396 arp-program visits,
  132 pending releases and12672 reset messages.
- 348 frames with input-buffer writes and294 actual Saturation-memory changes.
- Positive outer-step PCs for all eleven direct services plus5231D,5148C,
  53045 and524D1.

The original interpreter's `DSP::do_start` recursively executes an entire DO
loop inside one `execInterpreter` call. An observer around that outer call
cannot see Saturation5040F inside the queue loop. The checker therefore requires
its changed **original** coefficient-selection memory in frames with actual
queue callbacks; the subsequent complete memory comparison remains exact.
No zero nested-PC count is described as a missing firmware visit. Earlier
receipts that incorrectly required that count remain failed coverage attempts;
production processing was unchanged throughout this correction.

The native contract checks literal prefix/history words, pending-read
forwarding, the exact continuation, sparse successful composition through the
Engine endpoint, missing inputs, early/late/downstream/capacity/budget rollback,
invalid SSH/LA/registers and zero processing allocations. Optimized and
ASan/UBSan runs are recorded in the [scalar validation](../validation/ti2-native-global-frame.json).

Run `research/check_canonical_global_frame.py` with the authenticated firmware,
original source/build and `--force-interpreter`. Add `--ubsan --asan` for the
sanitized variant and use a fresh `--output` path. DSP Lab owns disposable
builds and firmware working memory. Private receipts retain provenance,
commands and failures; generated executables and memory images are removed.

The fresh combined `make -j4 all test` gate also passes all303 compiler targets,
including the earlier timing and arpeggiator additions. Its source hashes remain
stable, and the owned build symlink and complete disposable workspace are
removed. This is a functional native gate, not a sonic or CPU measurement.

Remaining requirements include genuine serial/IRQ event epochs, complete
ordinary startup/MIDI/source/cache/compiler/voice/output scheduling and normal
source/effect approximation replacement. No full-preset parity, desktop/ARM
hardware or CPU-performance qualification follows from this component join.
