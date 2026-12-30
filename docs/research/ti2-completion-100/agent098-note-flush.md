# Canonical note-control sweep

`ti2_canonical_note_flush.hpp` ports P51AA9 through51ACC. It writes the actual
X0 and L3 entry scratch, executes sixteen hardware-loop bodies, updates matching
records before synchronous CB4 dispatch, and restores X0/L3 through the original
epilogue. Y481A2 holds the **absolute record address plus one**, not a numeric
row index. After a callback the sweep reloads that cursor and advances six
words; a redirected cursor can revisit preceding records or reach neighboring
memory. Final R5 is499C1 only for an ordinary unredirected sweep.

The caller supplies actual M5 and, for a high part address, actual M4.
DSP Lab22502a6 provides full-register address advancement. Both the fixed-loop
R5 cursor and P1D6 R4 mapping use those actual modifiers; no guessed linear
mode is used. An unknown M4 is harmless only when the actual low-part result
does not depend on it. The wrapper promises its
actual R1/R4/R2/R5/N5/Y1/Y0/M5 outputs. Callback scratch registers outside this
explicit structure remain the concrete callback owner's responsibility.

The original cohort executes the actual wrapper with a declared CB4 observation
cut. Its deterministic DSP instruction continuation and native continuation
perform identical counter/target/cursor/X0/L3 stores. This tests wrapper
composition, not original CB4 arithmetic or audio playback. Each O2 and UBSan
build passes4096 scenarios,774144 exact memory/register checks,12276 callback
visits and1364 redirected positive cases. It includes low/external parts,
inactive rows, unmatched owners, forward/backward cursors and changed return
scratch. Native checks cover canonical prefix visibility, late missing data,
callback rejection, invalid addresses, capacity rollback, independent journals
and zero processing allocations. All scratch is DSP Lab-owned and removed.

The same kernel is intended for LiveOwner's existing shared queue and program
snapshot replay; it does not add a second queue. Full canonical frame execution,
CB4 scratch return closure, all M5 modes and ordinary playback remain separate
integration work.

`LiveOwner::noteOnCanonical` runs this sweep through its existing Runtime and
canonical CB4 dispatcher. It adopts the actual canonical queue words and
sequence, publishes the wrapper prefix before the callback, and rejoins newly
staged callback changes with that same scheduler. Its structural Call adapter
requires actual M5 and publishes only produced R5/N5 and restored part/Y words.
EntryR2 is optional: an unvisited descriptor leaves it unknown, while a matching
row produces the actual descriptor. No zero register is invented.

The note owner's P51AA9 continuation now adopts its actual returned part/partY,
so a structural callback replacing X0 is observed by subsequent admission.
Context also carries optional actual M2 for the queued MIDI-router continuation.
Seven native suites pass optimized and sanitized builds after these joins.
An initial nested transaction failed to forward the kernel's provisional
prefix into the LiveOwner dispatcher; the discriminating prefix test caught
this and the bridge now shares the provisional journals at the synchronous
call boundary. The failed receipt is retained.

The expanded sweep cohort on published DSP Lab22502a6 passes4,259,840 exact
checks per build,4096 scenarios and926 redirected positive cases. Fourteen
actual M5 and seven M4 modes cover linear, normal circular, reverse and valid
multiple-wrap modifiers, including real N4 and returned R4. Development-only
receipts against an editable shared helper remain separate from these immutable
pin results. Two initial compilation attempts omitted explicit optional-member
initializers and were rejected before execution.

The concrete CB4 endpoint bridge carries actual R1/R4 returns between sweep
iterations. A receiver declares its endpoint carrier through
`Receiver::CallbackRegisters`; ordinary word-only operations retain their
existing API. During canonical dispatch the bridge supplies optional actual
R3/R6/M0/M1/M6 plus actual M4/M5. Unknown modifiers remain unknown. The concrete
bank requires known linear M0/M1/M4/M5; the standalone wrapper retains its
broader explicit M4/M5 policies when composed with another qualified callback.

The temporary endpoint pointer exists only within synchronous dispatch and is
cleared on return or owner copies. A discriminating two-callback native test
makes the first endpoint return R1+6 and verifies that the next callback sees
that returned identity. The wrapper epilogue still restores its original X0
part and corresponding R4. Missing callback context rejects the entire
transaction without consuming records. Original CB4 endpoint arithmetic is
qualified by its separate receiver cohort; native bridge contracts do not
stand in for that original-instruction evidence.
