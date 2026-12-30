# Agent041 — original load and oscillator-quality owner

Actual investigator `/root/agent041_quality_owner`, exclusive slot-a, staged
baseline `53a455104a17b2e238e9233b23c765ebf1bbc5f0`. Seven new owned files only;
no Engine, Patch, existing headers, schema, wrapper or build file changes.
Single internal synthesis; Multi and external audio remain excluded.

`ti2_quality_owner.hpp` implements the real load/quality backend for the
agent037 governor. It performs original scalar, physical and instruction-profile
mutations. It does not represent these operations as success stubs or isolated
native flags. It remains a component, not complete original oscillator audio,
automatic MIDI rendering, or full-preset equivalence.

## Actual dispatch and state

`Owner(State&, PhysicalBank&, const Resources&)` borrows canonical original
state and physical source cells. These objects and resources must outlive the
owner; the caller serializes all access. Construction asserts no boot snapshot.
`State::unitY16` must explicitly be the original integer1; a missing unit is
not replaced with unity. Resources are prepared outside rendering, and all
service methods allocate nothing, lock nothing and perform no I/O.

`load(Word coordinate)` executes P54A35 and the three P54A59 profile dispatches,
including the original X54A2F override, current/prior X54A2C/D and stored cursor
cells X54A7A/8E/AA5 plus X54A2E. The effective load is stored before equality;
repeated effective values return before callbacks or target recalculation.
Different coordinates in the same table row still execute the callback. Profile
selection uses the original inclusive upper threshold and preserves the zero
row's no-op. No host CPU estimate supplies the coordinate.

The first profile executes P54AB6 against actual prior/current owner counts,
rebuilding state, achieved/requested span, cooldown and change marker. It
preserves the immediate owner/rebuild path, immediate span reduction, deferred
growth request and unchanged-span path. P54B1E runs immediately after that first
profile, before the maximum and oscillator-quality profiles. Its combined MACR
uses ties-to-even, then the original span minimum and cooldown override.

`qualityZero()` executes P56268 with actual ordinate0, producing X56267=9 for
Y16=1. Other table ordinates use the same original arithmetic. `cooldown()`
returns the actual shared X54144. `finishGlobalService(graphBusy)` executes
P54AE2 at its genuine end-of-global-service boundary, including countdown,
changed marker, deferred growth and actual X548D8 gate. Callers must use these
same span/target cells for musical/vector services, rather than aging a second
independent graph clock.

Accepted clock storage spans are64..512 with exponents6..9; achieved/requested
ordinates are0..3. A supplied deferred state whose service would grow beyond512
rejects without committing. This bound is not a blanket proof that arbitrary
corrupted/synthetic snapshots cannot reach another original instruction state.
All ordinary input words are signed24. Invalid owner/resource inputs reject
before mutation. `load` stages all owned mutable cells and commits on success;
free helper functions require their documented original input domains.

## Oscillator callbacks perform physical writes

P56274 produces actual Y34 and X4816D/F words, then executes P4F8E2 followed by
P4F8BB. The former updates original Y46A5C/D/E and the actual P4A3/P4A9/P4AA
instruction-profile cells. The latter addresses the original two-word
Y469CA..469CD quality rows. Its original equality test compares only the first
word; equal first words deliberately preserve the existing second word.

Both changed-quality paths execute the original physical refresh unless
X/Y545FD rebuilding is nonzero. They visit the actual X49236 count at literal
R0=`0x50 + i*0x32`, set Xphysical26 bit **0x16 = decimal22** (mask0x400000), and
copy Xphysical18 to X/Yphysical15, X/Yphysical16 and Xphysical23. They preserve
other dirty bits and every physical slot outside that original count. A refresh
requires count1..55; a skipped refresh does not manufacture an active voice.
The metadata pool's physical free operation does not clear these source cells.
Agent039 and the oscillator initializer use the same literal slot identities.

`oscillatorCode(resources,state)` returns the typed ordinary/alternate native
callback selection only when all three actual patch words match that original
resource profile. Unknown instruction epochs return unavailable. Quality is not
inferred from a UI label or one retained flag. The eventual oscillator renderer
must consume that selection and the real quality words; this component does not
claim to implement its entire waveform/interpolation kernel.

`Resources` retains three original load profiles, the two oscillator quality
rows and both three-instruction profiles. `parseResources(bytes,size)` strictly
parses the644-byte version1 private binary, using DSP Lab word readers. It
rejects wrong length/header, invalid/padded rows, callbacks or word bounds.
`research/extract_quality_owner.py` authenticates original instruction anchors
and emits the private binary plus provenance. This is a loader snapshot;
startup/live table, patch and state epochs remain the integrating owner's
responsibility. No firmware/resource values are embedded in maintained code.

## Qualification

The final recipe runs with an isolated installation of published DSP Lab
`69f0dfbd2f60086074c1f6837e28a5ae7e06eb76`. It requires that interpreter's actual
installed C++ include directory and records Git-install metadata, shared-header,
source, recipe, firmware, binary and resource hashes. DSP Lab owns temporary
compiler/executable/resource workspaces; cleanup is verified after completion.

The original OsTIrus interpreter passes139,266 cases, **57,795,390 compared
words**, maximum word error0, one successful MMU mapping and no stderr/fault:

- 32,768 complete P56274 quality sequences;
- 32,768 P56268 maximum calculations;
- 32,768 complete P54A35 three-profile load/override/equality sequences;
- 32,768 P54AE2 global-end services;
- 8,192 persistent threshold/override/load changes;
- two explicit P54B1E halfway coordinates.

Every case compares24 scalar/scratch words, three stored cursors, three actual
instruction patch words and all385 physical source words, including unchanged
slots. Original inputs vary physical count, retained source histories, unknown
initial patch words, graph/owner histories, rebuild state, thresholds and rails.

The explicit load0x104000/span64 case produces target202 in the original;
load0x10C000 produces224. The former exposed the older graph-clock helper's
half-up203 result. Root received this evidence and independently corrected the
existing helper; this patch does not edit that separately owned file.

Native O2 warnings-as-errors/pedantic and UBSan pass repeat/override semantics,
physical dirty/phase updates, rebuild preservation, paired-value equality,
unknown patch rejection, deferred lifecycle, invalid-resource atomicity, exact
rounding and allocation checks. A native composition case invokes the real
quality owner through agent037's governor. Its declared no-steal branch reports
retirement unavailable if requested; no fake successful retirement is supplied.
These are authored native fixtures, not original full-patch audio captures.

Private receipts and the exact reproducer are copied to campaign
`private/ti2-completion-100/agent041/`. Earlier passing receipts are retained as
superseded cohorts; final qualification uses the published installation. No
original mismatch is accepted with a tolerance, fitted gain or threshold change.

## Remaining integration

The runtime must bind one canonical quality/graph clock and physical source bank
to actual source initialization, graph construction, real event/ring service
ordering and agent039 retirement. The final oscillator source/interpolation
consumer, live resource/startup epoch qualification and complete program/voice
renderer remain separate. This investigator ran no full two-DSP boot/audio,
MPC/ARM, CPU or hardware acceptance campaign. No installation, commit or push
is included.
