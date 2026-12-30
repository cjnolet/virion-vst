# Agent026: retained matrix target and Patch Volume ownership

Agent026 used the exclusive slot-c snapshot with baseline tree
`8f25a9f449590447243c83d2f294d7ae616aaf23`. This work compares exact original
instruction words and native behavioral contracts; it does not establish whole
Single audio equivalence. Multi and external audio are excluded.

## Recovered boundary

The supplied loader independently maps destination1 through Y:$48214 to
value X:$47C07, exactly raw91's value cell. Its handler descriptor is X:$47C08,
callback P:$504B3. The actual assignment interpreter walk P:$51D5E–$51DA1
stores that descriptor in X:(target+$D5), seeds the retained X:$D6/$D7 pair
from the raw target base, and saves the base in Y:$D5. Destination1 therefore
owns the part Patch Volume receiver; a generic per-voice amplitude delta is
not its original coordinate.

`ti2_matrix_target.hpp` implements the recovered signed48 retained state,
original signed depth expansion, full-precision source/amount replacement,
negative-coordinate publication clamp, saturated transfers, attachment's
high-only read/round/high-only store, and owned-base MACR. Negative retained
history survives a zero publication. Source endpoint127 remains `0x7fffff`.
At depth−64 its raw coordinate contribution exceeds any ordinary raw91 base,
so publication reaches exactly zero without a source endpoint exception.

P:$233 and P:$244 accept the entire nonnegative signed24 target domain.
Their expanded coordinate saturates before the table lookup and P:$244 blend.
The existing channel-volume helper now admits that full domain. Its old invalid
input probe moved to `0x800000`, the first genuinely invalid coordinate; no audio
threshold or tolerance changed.

## Engine integration and native authoring

Engine retains each controller slot's unexpanded Q16 notification alongside its
exact expanded Q23 word. Selection clears both; idle worker synchronization
copies both. Only the native-authored destination1 amplitude consumer uses the
preexisting unexpanded notification divided by `127*65536`. Its unchanged held
sine fixture again reaches exact silence. Other TI controller consumers retain
the exact expanded Q23 view.

For patches with root-owned `ti2PatchVolumeControls=true`, Engine owns the
controller target's retained state and exposes
`optional<int32_t> ti2PatchVolumeCoordinate()` in receiver Q16 units. MIDI source
notifications, amount edits, source selection, target attachment/removal, base
edits and worker copies update that state. Repeated same-word notifications
still publish the retained state; identical patch snapshots do not synthesize
an event. The imported per-voice destination1 amplitude duplicate is removed.
A complete native `loadSingleProgram` explicitly reconstructs its cleared-source
target owner. This native API replay policy is not proof of every original
program-load target lifetime.

Only controller sources3–18 and disabled source0 are qualified here. Other
source families, depth feedback and assigned LFO destination1 mark the original
coordinate unavailable. Unsupported history remains unavailable until owners
are removed or a complete native program replay reconstructs the owner; there
is no floating-source quantization or native amplitude fallback.

**Imported audible completion remains pending:** this patch exposes the actual
raw receiver to the root/agent027/agent029 postmix word-bus work. It does not
replace calibrated native bus ingress, locate all remaining part/master fields,
or establish full original audible gain. Root owns that endpoint hookup and
raw91 schema/import/persistence integration. Native Patch snapshots preserve
explicit provenance; event-specific native gain edits must clear it in their
host setter.

## Checks and evidence

The final original interpreter run reports successful MMU setup and passes:

- 128 actual destination1 owner assignments and base seeds.
- 128 signed depth words.
- 65,536 mixed source/amount replacements, comparing published coordinates and
  both retained words.
- 131,072 high fractional P:$233/P:$244 words, covering every coordinate from
  `0x7f0000` through `0x7fffff`.
- 32,768 attachment/base-edit lifecycle cases, including saturated state.

The independent loader binding checker passes. Native matrix-target,
performance-matrix Engine, virus import and channel-volume tests pass. The
new matrix-target behavioral cohort also passes undefined-behavior sanitizing
and controller allocation checks. Existing virus import audio checks retain
exact silence and host-block independence assertions unchanged.

Early runs found a signedness build diagnostic, missing allocation-probe linkage,
an unavailable sandbox backing map, an incorrect checker register transfer, and
unmasked negative checker register writes that corrupted the adjacent emulated
register. Each was corrected before the qualified MMU run. A true implementation
failure at attachment case393 exposed premature saturation before rounding;
rounding the unsaturated ASR3 value before the original high-word transfer fixed
it. The repeated-notification behavioral case guards a separate publication
cadence error found during review. Concise failure records remain private.

Private receipts, command recipes, source/input hashes and final logs live under
`private/ti2-completion-100/agent026/` in the root campaign checkout. The public
scalar index is `docs/validation/ti2-completion-100-agent026.json`. Firmware,
loader images, extracted tables and audio remain private. DSP Lab
`audio_workspace()` removed every owned binary/workspace, including failed
attempts; no render/audio artifact was created. No install, commit, push,
restart, device operation or child investigator was performed.
