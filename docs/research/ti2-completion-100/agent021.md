# Agent021 — Single program owner retention and retirement

Actual investigator `/root/agent021_program_owners`, slot-b, staged baseline
tree `809ddf77282f673f5f4c49039174ecf27c2fd792`. This change owns only the new
owner header, original component checker, native test, receipt and report.
Engine, Effects, Patch, controller integration, build files and DSP Lab are
unchanged. Multi and external audio are excluded. Retaining multiple Single
program generations is distinct from user multitimbral Multi mode.

`ti2_program_owners.hpp` implements the original descriptor service and actual
main-graph tail detector, then supplies stable native storage for their
composition with fixed Character graphs. It introduces no selector fade,
silence threshold over a complete vector, arbitrary retirement duration,
floating-sum conversion or fallback algorithm.

## Recovered owner and allocator boundaries

P5427A preserves the old descriptor, then P5432C clears a 0x3f-word working
descriptor and allocates its backing storage through P53B71. That allocator
adds two metadata words and calls P53B0F, which scans its free extent table
for a sufficient extent and consumes the beginning. P542FF inserts the new
descriptor at the owner-list head; P542EB unlinks a retired descriptor.
P542B8 releases owned resources, including three graph resources, before
unlinking and freeing both descriptor allocation chains. This is a shared
heap, not evidence of a fixed Character-owner pool size. P53B0F's exhausted
table path reaches DEBUGGE. There is no proved original graceful voice-steal
or old-owner eviction fallback to reproduce.

`Pool<Capacity>` therefore declares an explicit **native storage budget**. It
does not claim that Capacity or its first-free native slot choice matches the
firmware heap. Allocation returns failure, preserving the preceding proved
P54270 demotion, without substituting an old graph for a requested new graph.
Subsequent note latching is blocked until a received event obtains storage.
No processing operation allocates memory. Per-owner stereo 1536-word rings,
fixed Character histories and stable voice bindings survive other receipts.

P5423A marks a new descriptor state8 for staged construction. P54259 marks
construction complete at state7 and invokes P5419E when the original common
gain enable X1F6D or queued-voice X1F47 requires activation. Otherwise state7
waits for admission. P5419E first reloads +11 from +10 on every call. State6
resumes at state5; state7 first marks same-identity owners with state>=4 as
state3, then becomes state5. Its reload/deadline becomes 0x33ae. This scan
does not migrate held voices or reset their Character histories.

The Pool API receives real selector/program events explicitly, including
same-selector and same-program events. It does not deduplicate values or
turn settings polling into received events. `constructed` publishes an
already validated fresh FixedRuntime. `latch` retains a stable owner pointer
for a new voice; `release` is for completion of that associated voice cohort,
**not MIDI note-off**. Descriptor `voices` (+4) and `scheduled` (+6) remain
original raw words, rather than inferred native envelope counts. Native
binding of their full original producers remains a controller/voice task.

## Exact service and tail detector

The `service` function executes one PDE0/P5414C decision. `visit` additionally
reports graph admission with the PDEF current-descriptor==X545FB exclusion;
that exclusion preserves preceding service state changes:

- State>=7 skips audio. State1 requests retirement immediately.
- State4 and ordinary state2 continue audio while +11 is nonzero and request
  retirement when it is zero.
- State3 waits for +4 voices. When those finish it enters state2, increments
  the global releasing-owner count, sets +13 to original Y17 and +11=0x89d,
  then runs audio. With voices remaining it follows the ordinary deadline.
- State5 with nonzero deadline runs audio. At deadline0 it still runs audio
  while +4 + +6 is positive or X1FAB is nonzero. Otherwise it enters state6,
  installs +11=0x204cc and requests the P53DD1 boundary.
- State6 subtracts literal64 from +11 per service visit, floors at zero,
  skips audio while positive, then requests the original successor-owner
  reconstruction boundary at P541FE.

`serviceOwner` maintains the native releasing-owner count. `retire` requires
the preceding service decision and no remaining associated voice/scheduled
words, unlinks the slot, releases its native-owned graph state and decrements
the counted state2 owner. State6 reconstruction is an explicit action for
the parent scheduler; it is not silently changed to deletion or a new fade.

P5CB83 appears at Single template56589 after Character56577 and the following
optional graph branch, before later main-graph nodes. It returns unchanged
when +4 + +6 is positive or common enable X1F6D is nonzero. Otherwise it
observes **only the first stereo word**: ABS(left)+ABS(right), retaining the
extended sum until subtracting prior +12 activity. A magnitude of change
strictly greater than literal64 reloads +11 from +10; otherwise it subtracts
original Y28 and floors at zero. The new +12 activity memory word saturates.
It is neither an all-sample energy detector nor a conventional amplitude
silence threshold.

For state2 the detector additionally executes P5CBA9..P5CBC5. It squares the
global releasing-owner count, preserves the low24 multiply result at the
0x37f boundary, multiplies by caller-supplied original Y44 with convergent
rounding, then applies descending +13 gain to every stereo sample with the
original individual transfers. Nonpositive final gain clears the deadline.
`tail<Frames>` accepts explicit actual Y22 length (1..512 supported here),
Y28 decrement, releasing-owner count and private Y44 word. No rate-dependent
release resource is guessed or embedded.

`characterVector` is a transactional 64-word Character-plus-detector seam.
Its input must already have passed that owner's insert highpass, common gain
and preceding main nodes. The optional branch between Character and the
detector must be disabled for the direct composition; otherwise invoke that
branch between separate Character and tail calls. This API does not implement
that intervening branch. Its output still needs
later main-graph nodes. Per-voice original targets/mixer histories belong to
each bound voice; use agent017/014's word producer and accumulateVoice on
that voice's owner rings, never a calibrated global native floating sum.

## Graph clocks and qualified scope

P000E65 explicitly loads Y29 into Y0 at E69 and calls P181. P181/P18E selects
the seven-word clock profile from Y[4F000+(Y29<<3)] into Y20..26, then sets
Y2D/E/F. E04's control graph uses the same entry profile operation. Adaptive
P54AB6 updates separate Y2A/B. Thus adaptive voice-graph spans are not by
themselves proof that the owner main graph enters with that span. Existing
live light-load cohorts observe Y29=6/Y22=64; the pool Character seam remains
bounded to that explicit domain. This work does not establish all nested
graph clock changes or universal fixed64 Character operation under load.

The original interpreter checker passes 32,768 owner service cases and
32,768 full tail-detector vectors (4,194,304 stereo sample words), checking
deadline, activity, release gain, every output word and unchanged branches.
Seed210021 covers states0..8, boundary deadlines0/1/63/64/65, active/scheduled
counts, common gain guards, original Y28 steps32/64/128, release counts0..79,
and arbitrary signed24 inputs/private release-rate replacements. Native O2
and UBSan checks pass old/new owner association and retained histories,
Character-vector composition, release accounting, actual detector retirement,
transactional rejection, storage failure and zero processing allocations.

This is a successfully MMU-mapped **one-interpreter component** experiment.
There is no new booted two-DSP full-audio capture, 512-byte readback result,
sample-accurate retirement timestamp, Engine integration or whole-patch parity
claim. Agent015's separately qualified held/new-note full-audio evidence is
context, not a new run by this investigator. P53DD1 side effects, exact
background construction/resource scheduling, all original voice counter
producers, rapid-edit coalescing and the special two-pass voice graph remain
parent integration requirements. Do not enable a global destructive reset.

Private scalar receipts retain final source/binary/input hashes and compiler
recipes under campaign `private/ti2-completion-100/agent021/`. Firmware SHA256
is `8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
The initial sandbox interpreter used shm fallback; its passing numerical
receipt is retained separately and superseded by the mapped rerun. DSP Lab
audio_workspace removed every owned object/binary after each case; no audio,
firmware, extracted tables or memory snapshots are in the patch. No commit,
push, install, device access or child investigator occurred.
