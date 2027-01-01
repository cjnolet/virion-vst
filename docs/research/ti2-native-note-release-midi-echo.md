# Native TI2 note release and MIDI echo

`ti2_canonical_note_release.hpp` implements the actual5356B physical release,
53569/53DF1 selected/deferred release and53D44 queue insertion. The canonical
arpeggiator now invokes this owner directly. Its523EB/523ED echo calls also run
through `ti2_canonical_midi_echo.hpp`, which supplies523F0/523F4 controller
feedback and52422 channel selection. The cold-default catalog uses that same
owner for controller feedback, replacing its previous unsupported callback.

These are native callable components. Complete incoming note dispatch, physical
note-on/legato, ordinary streaming activation and the remaining production
source/effect approximations still require completion. This change does not
establish a fallback-free engine.

## Processing and ownership

Physical release runs the actual key-scale note-off before scanning the live
physical pool. It preserves selected-part and pitch matching, Hold thresholds,
state3-to2 transitions and the actual release-velocity stores. The pool has the
firmware's maximum55 records. No voices, velocity values or key histories are
invented when backing memory is absent.

Deferred release uses actual selected/current/loaded program ownership, the
123457 queue tag and native53DAB finish. Backpressure follows the original
physical continuation. In the append branch, the subsequent selector comparison
consumes A returned by53DAB; reloading the saved selector changes the algorithm.
The retained comparison covers this ordering as well as queue-boundary aliases.

Echo preserves the part/forced-channel and inhibit gates, parallel memory reads,
original status/note/velocity words and the real four-word transmit queue. The
queue uses its actual modulo27F cursor and XFFFFC2 read-modify-write. Controller
feedback follows the real481A8 gate and native523FF/52430 transmission owners.
There is no host-MIDI delivery or invented interrupt/serial clock in this API.

```cpp
canonical_note_release::Result released;
auto releaseStatus = canonical_note_release::process(
    releaseEntry, registers, read, writes, released, maximumKeyScaleVisits);
auto echoStatus = canonical_midi_echo::process(
    echoEntry, registers, read, writes);
```

The APIs use the existing represented register State: unsigned24 R/N/M, signed24
data words and signed56 accumulators with24 fractional bits. Callers supply
actual entry context, live part/program/key/pool/queue memory and peripheral
state. Pending ordered writes precede backing reads, including X/Y aliases.
State, writes and release Result publish atomically on success; missing words,
invalid input/addressing, capacity and bounded key-scale failure preserve the
caller's values. Processing allocates no memory and invokes no firmware.

The arpeggiator Result aggregates physical/transient release counts and reports
whether any release queued or reached the physical scanner. Its `echoes` counter
counts native echo entry calls, including calls gated before transmission.
`callbacks` counts only the remaining external onset policies53379/5348D.
Those onset policies remain unqualified by this change.

## Qualification

The maintained checkers use independent native RAM and authenticated unmodified
TI2 FORCE_INTERPRETER execution with genuine MMU mapping. They compare complete
represented register output, physical RAM, peripheral readback, balanced return
stack/loops and pending interrupt state over three retained visits per scene.
Reference callback bodies are neither patched nor replaced.

The release cohort has640 scenes and1920 visits: all four direct release entries
plus128 arpeggiator-off scenes. It includes55-record pool boundaries, ownership
and pitch misses, duplicate key counts, Hold/state histories, queue append and
backpressure, selected/loaded program variants and live native echo output.
The separate echo cohort has640 scenes covering all five entries, both channel
policies, inhibit/controller gates and queue wrapping.

Native contracts independently check literal queue/transient/velocity words,
key counts, returned registers, rejecting external policies, provisional cursors,
late failure after staged MIDI I/O, capacity/missing/budget rollback and zero
processing allocations. See the [scalar validation](../validation/ti2-native-note-release-midi-echo.json)
for final receipts and combined regression gates.

Optimized and ASan/UBSan-qualified builds each pass2,013,319,680 exact checks
per new cohort with maximum error0. Release visits include1697 physical release
stores,436 transient transitions,456 queue insertions and1200 physical scans;
192 native arp release calls match192 actual53569 positives, and96 native echo
calls match96 actual523ED positives. Maximum release transaction size is84
writes. Echo has1020 sending visits,900 gated visits and maximum13 writes.

The existing880-scene arpeggiator regression passes2640 retained visits and
2,768,311,920 exact checks. The uncut52F34 cold-default regression passes769
callbacks,775 stages,43,362 boundary checks and2,359,317 exact checks under its
explicit loader/control-leaf and paused-peripheral fixture. That catalog run
retains its original gated feedback configuration; active feedback is qualified
by the separate echo cohort.

The final combined `make -j4 all test` gate passes all307 compiler targets and
runtime suites, including the previously added key-scaling owner. A fresh MPC
SDK native wrapper also passes19 host checks with0 warnings/failures,2090
restored parameters and an84,117-byte byte-identical re-saved state chunk.
Its18-page skin and6522-internal/2090-advertised profile are freshly generated
in a disposable snapshot. These gates neither install a plugin nor establish
full TI2 sonic parity or hardware performance.

Run `research/check_canonical_note_release.py` and
`research/check_canonical_midi_echo.py` with firmware, original source/build,
`--force-interpreter` and fresh output paths. Add `--ubsan --asan` for undefined
behavior and native address sanitizer contracts. The existing arpeggiator check
and `check_canonical_key_scale.py --boot-binding` exercise retained callers.
DSP Lab removes disposable executables and working firmware images; source,
scalar evidence and failed-attempt findings remain. Full source/FX replacement,
complete SR/interrupt epochs, full-preset sonic parity and desktop/ARM/device/CPU
qualification remain separate requirements.
