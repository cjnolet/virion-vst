# Agent016: performance-controller words reach the live matrix

The actual Engine TI matrix now consumes agent012's recovered per-slot Q23
controller caches. This change closes the helper-to-consumer gap for matrix
sources3–18. It does not claim the original fixed-point matrix MAC, complete
controller lifetime, part-volume admission/bus placement, or whole-instrument
TI2 audio parity.

The baseline is staged tree `b087b2f37f40d101fca8db94ab1e54d593f46fc4`
at HEAD `86c8168175c1c34a732f7e26135c4bc843c6597f` in the exclusive slot-c
checkout. Existing staged campaign changes were preserved. Only Engine,
the narrow slot helper, wrapper MIDI/source-event integration, new tests and
this report belong to this patch.

## Actual consumers and events

`Engine::midiControllerByte(controller,value)` preserves integer MIDI values.
It notifies the six slot caches before dispatching native wheel, channel-volume
and sustain routes. The recognized source map remains agent012's original
controller1,2,3,4,6,8,9,11,12,13,14,15,16,64,65,66. Each cache receives
`raw*65536`, except127 becomes `0x7fffff`; neither126 nor another raw byte is
normalized by127 for the TI matrix.

`tiSource(row,source,...)` reads that row's cache, checks its source identity,
and exposes the defined numerical view `double(word)/8388608`. Both the depth
prepass and ordinary destination legs consume the resulting per-row value.
Source3 therefore no longer borrows the native smoothed wheel. The native
wheel/modulation path and its normalized convenience API retain their existing
control behavior. Direct native `modWheel` edits do not synthesize TI MIDI.

`setPatch` rebinds only changed source identities after patch validation. An
identical snapshot does not imply a receiver event. The explicit
`assignTIMatrixSource(slot,source)` API clears the selected slot even when its
source is unchanged. Leaving the controller source family invalidates the old
subscription. Selecting a controller source never seeds it from global history.

The wrapper's actual MIDI handler and Soft Knob MIDI events call the byte API.
Source-editor selections, including repeated choices, increment a per-row
atomic event generation; the existing AudioSettings request carries those
generations into the render owner. After applying the patch snapshot and before
MIDI, the render owner applies each newly observed selection to all current
render banks. Repeated settings snapshots do not repeat an old selection.

Readiness restoration previously replayed the global last-controller array as
new MIDI. It now calls `restoreNativeControllerByte` through
`applySoftController(...,false)`, restoring the established native controls
without notifying or reseeding any TI slot. An actual deferred controller edit
still notifies the slots once it reaches the render owner.

`syncIdleVoiceBankFrom` copies the entire fixed-size PerformanceMatrixSlots
value, containing both source identities and words, after applying the primary
patch. A new worker therefore observes the primary slot histories, including a
recently cleared slot. It does not recreate them from the global controller
array. No allocation, locking or audio I/O was added to these paths.

No clear-on-panic/prepare/program-load law was inferred. The previous global
floating controller array is removed; panic does not clear the new recovered
slot state. Complete original reset/program-load ownership is still open.
CC7 keeps its existing compatibility channel-volume route; this patch does not
invent CC7/11 admission flags, a second Expression gain, or a CC8 pan law.

## Validation

The final native test cohort passes with C++17, `-O2 -Wall -Wextra -Werror
-pedantic`, the documented macOS libc++ include path, and the campaign DSP Lab
runtime headers. All temporary binaries and fixture copies use DSP Lab's
`audio_workspace()` and were removed on exit.

- Existing `ti2_performance_controllers_test`: recovered helper regressions pass.
- New `ti2_performance_matrix_engine_test`: all16 controller sources, all128
  MIDI bytes and all6 slots give12,288 live-cache endpoint checks. It also
  checks independent slot histories, changed-source reset, same-source explicit
  reselection, unchanged-snapshot preservation, unmatched MIDI, 126/127,
  source-family exit, native wheel isolation, invalid MIDI rejection, idle-bank
  ID/value copies and independent worker history.
- The new native test renders a deterministic saw fixture at48kHz for2048
  frames. CC1, CC8 and CC11 each have nonzero audible positive controls and
  exact null controls for zero, unrelated MIDI and source reselection. Both
  ordinary pitch and depth-to-depth matrix routes respond. MIDI126 differs
  from127. Callback sizes32 and37 give identical samples. Selected receiver,
  source-assignment, idle-sync, note-on and render operations allocate zero.
- New `ti2_performance_matrix_adapter_test` compiles and executes the actual
  wrapper. Raw CC1/8/11/64/65/66 reach the proper cache, 126/127 remain distinct,
  a source-editor same-ID assignment clears the live slot, and repeating a
  settings snapshot after subsequent MIDI does not clear it again.
- Existing `features_test`, `engine_test` and `patch_update_test` all pass,
  including realtime allocation behavior and530 serialized field comparisons.
- `git diff --check` passes.

These are native integration tests. They are distinct from agent012's retained
original-interpreter qualification:65,664 source-expansion cases,768 slot
update/selection cases and6,144 CC7/8/11 receiver cases. The parent successful
MMU receipt is `private/ti2-completion-100/agent012/mmu-receipt.json` in the
campaign checkout. The original arithmetic and firmware mapping were reused;
no new original firmware capture was performed here. No full two-DSP audio
render or512-byte program-readback claim is made by this report.

The first local compile lacked the documented macOS libc++ include flag. A
subsequent prematurely timed-out attempt was stopped before producing a result.
The first adapter execution omitted the required EDM bank fixture; the second
left the constructor's resource-dependent factory patch active. Both fixture
failures are retained, and the final adapter test loads a complete simple Patch
snapshot with the EDM bank assets present. None of these attempts is counted as
a pass or suppressed. DSP Lab's SIGTERM cleanup handler covers the timed-out
workspace; the recorded final workspaces are verified absent.

Private recipes, exact commands, scalar results, failure records and source
hashes are retained in `private/ti2-completion-100/agent016/`. No generated
binaries, rendered audio, object files or temporary fixture trees are retained.
The root Makefile and existing adapter test were intentionally left untouched;
the parent must register the new native and SDK-dependent wrapper tests in its
chosen aggregate gates. Native plugin packaging, full host-simulator release
validation, ARM/device and whole-original-audio qualification remain separate.
