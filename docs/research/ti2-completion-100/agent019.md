# Agent019: Single program events and performance-controller lifetime

The live six-slot TI controller caches now distinguish a complete Single program
load from an incremental patch snapshot. Actual factory/browser loads and
successful complete host-state restores publish an event to the render owner;
that owner invokes `Engine::loadSingleProgram` on each active bank. Even an
identical reload reselects all six source receivers and clears their caches.
Unchanged `setPatch` snapshots preserve cache history. Invalid program loads
leave it intact. Existing explicit same-source editor reselection still clears
only the selected slot. Idle workers still copy slot IDs and words together.

The frozen input is tree `adeb7908ef4d5bdecc1c0883fef55bc6f72521fd`, above
published HEAD `86c8168175c1c34a732f7e26135c4bc843c6597f`. Its staged campaign
changes were preserved. This patch owns Engine/controller/program paths,
wrapper event transport, narrow controller notification support, focused checks
and this report. The parent subsequently authorized the two existing-test
corrections described below. No effects/Patch/schema/Makefile/build-script or
`mpc_adapter_test.cpp` edits belong to this investigator.

## Original ownership evidence

The supplied OS5.1.7 firmware SHA256 is
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
The new loader checker composes the existing DSP Lab reconstruction adapter.
It authenticates the actual Single path P:$561AA: P:$561BF establishes
Y:$481A6 with the part owner, P:$561C1 clears Y:$481A7, P:$561CB calls
P:$52F75, and P:$561D4 clears the bulk context. This is distinct from the
previously identified P:$526B3 multi-part bulk caller.

P:$52F75 replays descriptors unconditionally, invokes their stored callbacks,
and stops at callback P:$52F89 at ordinal512. In this table the six matrix-source
descriptors are ordinals192,195,200,231,234,237, all before that sentinel.
Their callbacks are the already authenticated source-selector paths that clear
Y:$5 before each slot updater. The replay contains no previous-byte equality
check. A complete load therefore clears unchanged source assignments too;
a mere native snapshot does not constitute that event.

The original loader binds CC121 to P:$519B0, NOP/RTS. It does not reset the
matrix caches, wheel, sustain or channel-volume words. CC120 binds P:$53629,
which bulk-gates then performs note/owner cleanup through P:$5362B, without
controller descriptor replay or postmix effect reset. CC123 binds P:$535DF:
its normal admitted path resets note queues, value0 enters the release-status
loop, value$55 enters the distinct P:$5361E/P:$54522 owner-destruction path,
and other values leave existing voice status untouched. The original sustain
receiver is not assigned by any of these callbacks.

The new original-interpreter checker executes768 cases: all128 raw bytes for
CC120/121/123, in both bulk contexts. With an empty owner graph and one
note-status entry, all six slot words, CC7/11 words and sustain words remain
unchanged. CC123 zero changes note status to$FF0000; other bytes leave this
entry unchanged. The final run reports successful single-MMU setup. This is
component qualification, not a booted two-DSP audio reference or an exhaustive
voice-owner allocator test. Original instruction identity separately establishes
$55's owner-destruction branch; a populated original graph was not captured.

## Native integration and compatibility

CC120 now stops voices and routed notes while preserving postmix effects,
SRC history, native performance controls and six matrix caches. It no longer
calls the stronger native `panic` or zeroes the UI's remembered controllers.
CC123 carries its raw byte: zero releases voices,85 stops the current native
voice owners, and other bytes reset key/arp queues without releasing sounding
voices. Sustain remains latched. CC121 is explicitly a no-op. The existing
host/setup `panic` remains a separate policy: it resets its established native
controls/effects while retaining TI slot histories. No firmware-equivalent
native-panic default is claimed.

The parent found agent016 had unintentionally removed public `modWheel` and
`EventType::modWheel` performance semantics used by existing tests and the CLI.
They now notify matching per-slot caches through the recovered fractional Q16
source expansion; native wheel smoothing remains separate. Readiness restoration
uses `restoreNativeControllerByte`, which updates native wheel control directly
and does not notify TI slots. The agent016 test now verifies both behaviors.
Integer `midiControllerByte` retains all original byte endpoints.

`EventType::midiController` is appended, preserving previous enum values.
Its sample-scheduled payload is `event.note=controller`, `event.value=raw byte`;
only integral finite0..127 coordinates are accepted. Invalid values/controllers
are ignored without mutation. The parent owns CLI parser/documentation wiring.

## Validation and retained failures

All native checks use C++17, `-O2 -Wall -Wextra -Werror -pedantic`, the documented
macOS libc++ headers and the campaign DSP Lab runtime headers. Passing checks:

- New controller-lifecycle native test: all six caches, same/changed full
  program load versus snapshot, invalid-load preservation, worker copies,
  selected zero-allocation paths, strict raw scheduled MIDI, all128 CC123
  values, CC120 retained delay tail and distinct stronger native panic.
- New actual-wrapper lifecycle test: repeated identical complete chunk reload,
  post-load MIDI, unchanged subsequent snapshots, source-editor reselection,
  raw endpoints and CC120/121/123 retained caches.
- Existing actual-wrapper agent016 matrix test; existing live-matrix engine,
  features, engine, patch-update and polyphony-budget tests.
- Existing filter test after the two supported fixture corrections below.
- Original loader identities and768 original callback cases with successful
  single MMU; `git diff --check`.

The first native launch had a one-second tool timeout during compile; it was
rerun with an adequate timeout. The first original sandbox invocation returned
its component checks but logged `shm_open failed`; it is excluded from the
MMU-qualified result. Both failures are retained in `failures.json`.

The existing filter test held eleven simultaneous automatic Engines in `main`.
At the default8,372,224-byte stack, both frozen input and candidate tests
returned-11 before diagnostics. Both have `sizeof(Engine)=985472`; this
investigator added no Engine storage. The compiler's frozen-input main frame
is11,050,496 bytes. Published86c has `sizeof(Engine)=968128` and an old fixture
frame10,859,728 bytes. After moving only those eleven test owners to heap,
the candidate main frame is220,320 bytes; all lifetimes/checks remain intact.
This is a test ownership repair, not a global stack-limit override. Multiple
large automatic Engine objects remain a public stack-usage limitation.

After reaching its assertions, that test exposed its old expected quarter-wheel
coordinate32/127. Original source expansion gives `$200000/8388608 =32/128`.
The expected source coordinate was corrected without changing the physical
wheel request, scale formula, or1e-5 tolerance. The initial semantic failure and
final pass are retained. Root explicitly authorized these fixture changes.

Private recipes, source/firmware hashes, failures, compiler prologues and scalar
receipts are retained under `private/ti2-completion-100/agent019/` in the campaign
checkout. DSP Lab `audio_workspace()` owns disposable binaries, fixture copies
and assemblies. Every identified completed workspace is verified absent; no
binary/audio/compiler cache is retained. The initial timed-out invocation did
not retain a workspace identifier. The input firmware/disassembly remains in
its original private location.

This does not establish complete TI2 parity. Full fixed-point matrix MAC,
CC7/11 part-volume admission/bus integration, retained old graph owners across
program edits, full populated original voice destruction, complete program-load
native control defaults, full two-DSP audio/readback qualification, ARM/device,
packaging and the broad MPC worker suite remain separate parent-owned work.
Multi/external-audio were excluded. No gain fitting or new controller curve was
introduced.
