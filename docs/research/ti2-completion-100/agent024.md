# Agent024 — Split two-pass voice dispatch

Actual investigator `/root/agent024_two_pass_voice`, exclusive slot-c. Baseline
staged tree `a612421b78cfb1ea5feb1e87e9e989f20dfa2c29` is preserved. This change
owns new specialized headers, original-instruction checker, native test, static
route check and this report. No Engine/Patch/effects/schema/build/shared-DSP
change or ordinary voice-gain implementation change is included.

## Admission and original route

A fresh DSP Lab loader reconstruction proves Y46AD3=50201. Original raw53's
47BBC handler4FF5C indexes Y46AD0+(raw53&3), then4FF6B stores the callback in
X(partR1+20). Values0/1/2/3 select A92/AC5/A91/50201. Thus this graph is Split,
required in Single mode; it is not an external-input-only path. The executable
`research/check_voice_two_pass_route.py` asserts the descriptor, routing rows,
setter, B8A special jump and both original B93 calls. This is static original
reachability, not a live preset observation or whole-patch sound claim.

## Complete gain and bus boundary

`ti2_voice_two_pass.hpp::processTwoPass` implements B8A/P50444 through both
complete B93 calls, including P50463 dirty source handling, original gain/pan
arithmetic and stereo P10D2 ring accumulation. Inputs are signed24 original
controls, private pan coefficients, original filtered X/Y vectors, original
voice level/ramp, voice dirty and ring geometry. TwoPassHistory owns the two
three-word histories at voice24..26 and27..29. The vectors have2..128 words;
caller supplies the correctly positioned original source partition and reduced
ring offset. No clock, native-unit conversion or gain approximation is inferred.

It consumes/clears voice dirty once, carries effective Y3A between passes,
sets the copied voice control to positive maximum then signed minimum, applies
both source callbacks, copies the original Y vector into X before pass two,
and preserves the caller's original control. Both passes accumulate into both
rings in original order. Y is unchanged; final X contains dirty-processed Y.
The result retains each pre-mixer Trace and each post-mixer X46D01/03 value.
All input validation precedes mutations; sources/history/rings are distinct
caller-owned storage. Calls allocate no memory. Existing DSP Lab integer
transfers and the already validated insert bus perform the arithmetic.

**This supersedes the bus integration seam in agent017's report.** BAE/BB0
emit OLD gain*left/right into X46D01/03. At BD7, R2 points to NEW left history;
P10E1 reads this new history as target and P10E4 multiplies it by X1F86 fade.
P10E5 reads X46D01/03 as the previous interpolation target. Therefore seed a
local insert_bus::VoiceHistory with Trace.targets and pass NEW history.left or
history.right as accumulateVoice's target. There is no independent persistent
mixer history for this connected B93 path: BAE/BB0 overwrite it on every call.
Passing Trace.targets as target is wrong. `processAndAccumulate` supplies this
corrected complete ordinary B8A..BFA composition, preserving processVector's
source/gain outputs and rejecting special graphs without mutation. Ordinary
`ti2_voice_gain.hpp` is unchanged.

## Source kernel and precise upstream limit

`ti2_split_filter_words.hpp::processSplitSource` recovers P50201..5021C using
DSP Lab's maintained fixedSecondOrder24Q22. XB30..B34 are current Q22
{b0,b1,b2,addedFeedback1,addedFeedback2}; Y(R0)..Y(R0+3) hold the two input and
two output histories. SR bit11 scaling and MACR give a single nearest-even
Q22 transfer with signed24 saturation. The raw physical history order rotates
for odd vector lengths; the API preserves that order rather than normalizing
or resetting it. Standalone kernel counts1..128 are checked; the count1 oracle
uses linear source addressing, since M6=0 means bit reverse rather than a
one-word circular buffer. The two-pass contract starts at2.

P50201 reads X source and writes ONLY X source. Its Y histories are not the Y
source buffer. `exchangeSplitVectors` separately recovers P50184..5018B and
the identical loop at50179: a long-memory move loads X1 from X memory and X0
from Y memory, followed by crossed stores, exchanging the two source vectors.
It is not a no-op or a copy-only filter replacement.

These kernels do not establish the whole Split filter graph. The normal
original caller invokes P938 at56446 and P98D at5644E before B8A at56453.
P938/P98D form controls, P978/9DF select the coefficient/callback descriptor,
A05..A2A build coefficients, A2C calls the selected callback indirectly and A2D
continues through the selected return. The high-saturation branch at4FFD2
calls5013A; its50201 guard selects50179, swaps X/Y and patches the vector output
site to Y. After its specialized body,500C1..500C4 rechecks50201 and calls50184
to exchange the vectors. These control, coefficient and other filter/saturation
producers remain upstream work; neither this source kernel nor two-pass gain
fabricates the missing Y channel. Root must bind the original resulting X/Y
vectors before enabling this path in Engine. No complete Split/full-patch parity
or Engine integration is claimed here.

## Validation and retained evidence

`comparison/reference/voice_two_pass_check.cpp` executes caller-supplied original
internal/program instructions in the OsTIrus interpreter. Seed240057 covers8192
Split and8192 ordinary complete vectors, all sizes2..128, dirty bits0..3,
cancelled/ramped dirty sources, signed rails, fractional gains, sentinel targets,
active/silent passes, constant and interpolating mixer branches, offsets including
1535/1534 wrap, shifts0..8 and source partitions. Alternating cases use the actual
privately extracted original pan resource, others arbitrary signed24 coefficients.
Intermediate B97..BD6 targets and effective dirty are checked before each mixer;
pass-one post-mixer targets are checked before control/source replacement. Final
checks include both full rings, both histories, both source vectors, final targets,
control save/restore, source pointer/modulo restore and published amplitude source.
52,707,202 final words match exactly, max word error0;23,281 pass histories are
nonzero in this cohort. Ordinary source/gain null checks compare the unchanged
processVector API directly.

Another8192 original P50201 vectors check1,056,768 source words and all four
physical histories, with coefficient/sample rails, recurrent histories and odd
sizes1..128;8192 original P50184 vector exchanges also match exactly. The final
qualified component run prints one successful MMU mapping, no MMU fallback or
emulator fault and exact agreement. This is a one-DSP component oracle, not a
two-MMU full audio/readback qualification. No full audio was rendered.

Native O2 and UBSan checks pass with Wall/Wextra/Werror/pedantic, covering
control restore, source replacement, shared dirty, invalid-state atomicity,
ordinary nulls and source/history transfers. The existing voice-gain test passes
unchanged. Earlier sandbox runs had shared-memory mapping failure and are not
used as qualified references; the first fallback receipt is retained. A native
test declaration initially combined different auto types; its compile failure
receipt is retained and the declaration corrected. An early ordinary checker
incorrectly required P50444-only R0 restoration; the corrected ordinary contract
checks its actual unchanged control and source/modulo restore instead. No runtime
arithmetic was changed to accommodate those harness corrections.

Private scalar receipts, input/source hashes, exact compiler/run arguments,
static route proof and reproducible Python recipe reside under campaign root
`private/ti2-completion-100/agent024/`. Private firmware, pan tables and audio are
not included. Every executable and generated pan resource used DSP Lab
`audio_workspace()`; final receipt verifies the workspace no longer exists.
Owned temporary runner and Python bytecode were removed. The maintained worktree
sources and exported patch remain for root's integration/review.
