# Agent012: performance controller receiver and matrix source words

This bounded implementation recovers controller source values, matrix-slot
selection seeds and CC7/8/11 receiver ownership from the locally supplied TI2
OS5.1.7 firmware and the OsTIrus DSP interpreter. It adds exact word APIs and
focused checks. Engine/worker integration and complete audio qualification
remain parent-owned work; these helpers do not establish complete TI2 parity.

## Recovered behavior

The original source-pointer table, checked directly in the reconstructed loader
image, maps matrix sources3–18 to controllers1,2,3,4,6,8,9,11,12,13,14,15,16,64,65,66.
Source8 is Balance CC8; source10 is Expression CC11. The source-selection
instructions and the loader callbacks for CC7/8/11 are checked independently
against the supplied firmware. No original tables are embedded in this change.

P:$CB9–$CBE expands the unexpanded incoming Q16 value as `raw` below126 and
`2*raw-126` from126 upward, then transfers it with signed24 saturation. All128
MIDI source words are therefore `value*65536` except127, which is `0x7FFFFF`.
Fractional input above126 follows the expansion before saturating. A normalized
view is the resulting word divided by8388608, not MIDI value divided by127.

The six controller-source matrix caches use Y(part+$B3/$B5/$B7/$BB/$BD/$BF).
Source selection explicitly clears the notification seed, then stores that zero
through the selected slot's updater. Selecting a source therefore does not seed
that slot from a global last-controller value. `PerformanceMatrixSlots` preserves
this behavior and fans subsequent recognized MIDI events to matching slots.
`PerformanceMatrixWords` separately provides plain per-controller value storage;
it does not replace the per-slot caches or establish their full lifecycle.

CC8's simple callback aborts through P:$21E when Y:$481A6 is nonzero. Otherwise
it marks the part and writes the supplied receiver target. It does not compute
a standalone pan law. The parent-owned whole-instrument captures distinguish
direct parameter8 edits from actual MIDI CC8 even with identical stored512-byte
targets; do not route a stored program edit as a MIDI performance event.

CC7 uses the same early context abort. CC11 instead substitutes127 when that
context is nonzero. Both volume callbacks then mark the part, and require
Y(partY+$2A) and X:$48101 to be nonzero before storing their performance words
and entering the common part-volume coefficient composer. CC7 writes X(part+$28);
CC11 writes X(part+$29). These words remain unexpanded Q16 coordinates.
`performanceVolumeReceive` reproduces those gates and result actions.

The observed bulk-load caller sets Y:$481A6 before dispatching receivers and
clears it afterward. That proves this particular program-load context; it does
not prove every reset, panic or mode transition has the same ownership.

`performancePartVolume` binds Expression to the previously recovered
`PartVolumeControls.field29Q16`. It delegates all arithmetic to agent004's exact
P:$504B8 coefficient composition. Patch volume, field2a and modeBit22 remain
explicit caller inputs. No secondary Expression gain curve is introduced.

## Parent integration instructions

1. Preserve the original integer MIDI byte at ingress. Deliver actual MIDI
   CC events to `PerformanceMatrixSlots::receiveMidi`; source assignment calls
   `bindControllerSource` even when reselecting the same source. Other source
   families require their own existing paths. Program-target descriptor writes
   alone must not synthesize performance-controller events.
2. Consume each slot's word at the existing modulation arithmetic boundary.
   If an interim native floating consumer is retained, its explicit numerical
   view is `double(word)/8388608.`. That bridge alone does not recover the
   original fixed-point matrix multiply, accumulation, target transfer or cadence.
3. Feed CC7/11 into `performanceVolumeReceive` with the actual established
   receiver context. On `write`, update the appropriate performance word; on
   `recomputePartVolume`, call the original common composer using
   `performancePartVolume(channel, expression, patch, field2a, bit22)`.
   Do not invent always-enabled context flags or apply Expression twice.
4. Copy source IDs, per-slot cached words and performance-volume words together
   to idle worker banks. The value types are fixed-size and trivially copyable.
   Constructors take explicit owner snapshots. No guessed prepare, all-notes-off,
   panic or reset default has been added.
5. Integrate the exact part coefficient at the established original bus stage.
   Agent004's normalized CC7 endpoint bridge is explicitly a separate existing
   compatibility bridge, not proof of the complete original gain/lifetime path.

## Validation and limits

- 65,664 original source-expansion cases pass: all128 MIDI inputs plus65,536
  deterministic fractional Q16 coordinates. Both original unexpanded X:$5 and
  expanded Y:$5 words are compared.
- 768 original slot cases pass: all128 MIDI values at each of six update
  boundaries, each followed by the original source-selection zero seed/store.
- 6,144 original CC7/8/11 cases pass:128 integer plus128 fractional coordinates
  across all eight context/admission combinations. Tests compare receiver
  ownership, the part marker and common-composer entry.
- The independent loader checker passes all16 source bindings and the three
  receiver callback identities against the supplied firmware.
- Native behavior tests and undefined-behavior sanitization pass, covering
  invalid inputs, source rebinds, event fanout, independent copies and Expression
  ownership. No audio engine changes were made in this child scope.

The original checks invoke the OsTIrus interpreter for isolated routines. The
initial sandbox runs reported an unavailable shared-memory backing store.
A parent rerun with the required MMU backing map passed the same 65,664 source,
768 slot and 6,144 receiver cases, with successful MMU setup. This remains a
component check; it does not boot the two-DSP audio reference or make audio
equivalence claims. No new
whole-instrument audio capture was performed by agent012. Parent-owned qualified
CC8 audio evidence remains separate, including both MMUs, zero faults and exact
initial/final512-byte readbacks.

Private receipts, build recipes, source hashes and compiler/interpreter logs are
retained under `private/ti2-completion-100/agent012/` in the campaign checkout,
including the parent's `mmu-receipt.json`. DSP Lab's
`audio_workspace()` owned every temporary executable; both runs removed their
scratch on exit. No generated binary or audio remains. No failed test or render
was suppressed. The private bindings receipt includes firmware provenance;
firmware, disassembly and extracted images remain local and ignored.
