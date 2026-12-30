# Agent014: original voice accumulation and insert-bus boundary

Actual investigator `/root/agent014_fx_bus`, exclusive slot-b worktree. This
implements the connected original word producer instead of inventing a scalar
conversion from the existing native floating voice sum. No Engine, Effects,
Patch, shared DSP, schema or UI files are changed.

## Delivered original-word composition

`ti2_insert_bus.hpp` composes DSP Lab's convergent integer transfers into the
original TI2 `P10CC/P10D2` voice-to-ring operation. Its arguments are original
signed24 source, target and fade words, caller-owned preceding-target history,
explicit vector length, shift and already reduced ring offset. It retains the
1536-word Y ring, per-voice MACR rounding and limiting, original sentinel,
coefficient ramps, wrap and source-prefetch behavior. It allocates no memory
and supplies no inferred clock, automatic reset, normalized audio conversion,
parameter mapping or approximate gain. Source storage must be distinct from
the destination ring, reflecting the original X/Y memory separation.

The initial target multiply keeps its extended accumulator until NEG/ramp
calculation. In particular, `(-1)*(-1)` retains positive unity even though the
preceding-target memory word limits to `0x7fffff`. Limiting the accumulator at
the earlier transfer changes audio. The original stable-gain branch also
carries its source prefetch across the ring split. When the first span contains
one word, the first wrapped output reuses that source word. The implementation
preserves this measured original behavior; the ramp branch differs.

`takeInsertVector` implements the observed global node's 64-word literal copy
into the insert vector, followed by clearing those Y source words. It requires
the caller's aligned ring offset. Both operations reject invalid input before
mutating output/history. Neither function interprets readiness as whole-patch
or floating-bus fidelity.

## Connected routing and exact integration seam

The primary Single template copies its stereo Y ring into X buses `1E80/1EC0`
through node `5CC08` at template positions `5652D/56530`. Runtime `5CC0E` reads
its ring pointer through `1F50/1F51`, adds offset `X54139`, copies 64 words,
then clears that source span. There is no float conversion or scale change at
this boundary.

The template then runs its stereo first-order highpass (`5951F`, template
`5655B/5655E`) in place, followed by the common gain node (`5AF59`, target
`X1F6E`), the conditional/gate and Filter Bank branch, and Character's template
at `56577..5657E` on the same X buses. `X1F6E` is startup/gate fade state;
its writers include internal `E53..E64` and `54259..54268`. Treating it as a
patch-volume calibration would be incorrect.

The voice producer calls the ring accumulator from internal `BE4/BF3`, with
source vector `X:C00`, channel gain targets `X46D01/X46D03`, ring-pointer
locations `X1F50/X1F51`, and fade `X1F86`. The target coefficients are produced
by `B8A..BB0`; their complete native binding belongs to the next producer task.
The new API does not replace those targets with native doubles.

In current Engine scalar rendering, `processWord` outputs become doubles by
division by `1048576.0`, followed by floating pan, amplitude, velocity, punch,
modulation, tails and voice accumulation. The summed value receives patch and
channel gain before `processEffects`; its highpass bridge clamps and calls
`llround(value*8388608)`. Paired rendering has corresponding
`finishFilteredVoice`/`finishVoice` seams. `virusPatchVolume` explicitly remains
an end-to-end sine calibration, not recovered arithmetic.

The next integration must preserve the actual original source/filter/mix word
before those floating products, supply original left/right target words and
fade/history, accumulate voices individually, drain the original ring, then
run word highpass and Character. Native filter doubles use a `2^20` scale,
whereas the post-sum highpass bridge uses `2^23`; this observation does not
license inserting a factor eight around the complete calibrated native chain.

A direct original-instruction counterexample rules out any scalar conversion
of the existing double sum as an exact substitute. Two source samples of value1, each
with half-scale gain, each round to zero when accumulated separately into an
empty original ring. One source sample of value2 at the same half gain produces one
word. The unquantized floating sums are equal. A function of that sum cannot
recover both original results. The native test retains this collision.

## Original observation qualification

`comparison/ti2_character_bus_probe.py` observes the actual ring source at the
relocated `P5CC10` NOP, resolved through `X[5CC08]`. The generated node is
entered through an indirect jump. A local single-instruction JIT policy covers
the complete node; records must have site `1B18`, observed PC `1B19`, unchanged
X destination `1E80/1EC0`, descriptor pointer `1F50/1F51`, and linear M6.
Read-only samplers select only the channel being copied. The other channel's
memory is not conflated with this boundary. Host callback context remains a
host-context label, not an absolute original sample-retirement clock.

At 44.1 and 48 kHz, each neutral selector0/Amount0 arm and Bass Enhancer6 arm
requires freshly calibrated untouched, repeated untouched, and observed
complete WAV equality, both complete 512-byte readbacks, two MMU mappings,
zero emulator faults, finite nonsilent stereo output, and the exact qualified
callback position. Selector0 is neutral Analog Boost here, not a global effect
bypass. The note starts at host frame65536, releases at98304, and rendering
ends at114688, with256-frame host callbacks and observer install at65024.
All original-derived captures and coefficient/state data remain private.

The 48 kHz arms have 1116 qualified copies on DSP0 (558 per channel), no DSP1
copies, a pre-highpass source peak of88053 words, and no source rail words.
The complete selected source word streams are identical between the arms.
At 44.1 kHz each has1114 copies (557 per channel). The complete source null
fails: the neutral peak is85281 words with no rails; the Bass Enhancer arm has
19 minimum-word rails on the left, at early host contexts65536..66048 and ring
offsets0..512. Both arms use exactly one left and one right copy descriptor
throughout capture, so the trace does not interleave old/new copy owners.
The complete matched source comparison finds13 differing vectors and751
words, maximum word error8388613, from a right-channel ring offset1472 at host
context65536 through left offset704 at66304. All later captured source vectors
match exactly; the primary complete null still fails. Every paired channel,
ring-offset and host-context tuple matches. Different initial owner/ring state
across program construction remains a candidate cause. This failure is retained without normalizing, excluding the
initial span, fitting gain or claiming a universal source null.

## Validation, provenance and cleanup

The original interpreter checker `comparison/reference/insert_bus_check.cpp`
passes4096 directed/random vectors,175616 output words,4096 exact preceding
histories, and1536 literal copy/clear words. Cases include1..128 frames,
shift0..8, wrapping/nonwrapping offsets, signed endpoints, ties, saturation,
sentinel and the prefetch split. Every destination-ring word is checked,
including words outside the active span. Native O2 warnings-as-errors and
UBSan tests pass, including transactional rejection, rounding collision,
source wrap, saturation, sentinel and vector draining.

The checker links the supplied OsTIrus interpreter libraries and reads the
private original loader words; native processing contains no interpreter or
firmware payload. The explicit development include is
`../dsp-lab-ti2-completion-100/src/dsp_lab/include`. The existing DSP Lab
capture header currently lives in the maintained clock-round5 include tree;
it is used directly, not copied or vendored into Virion.

The public scalar receipt is `docs/validation/ti2-completion-100-agent014.json`.
Private concise receipts, source/binary/firmware hashes, exact build recipes
and run diagnostics are retained under campaign
`private/ti2-completion-100/agent014/`. The firmware hash is
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
The probe's original source, observer header and binaries are separately hashed.
Retained failed attempts include an externally timed-out build, initial
namespace/setup mistakes, the discovery of the original one-word prefetch
case, and the extended-unity multiply boundary. Earlier stock-JIT callbacks
reported delayed PC1B25 and were not promoted to a precise input tap.

DSP Lab workspaces remove every owned executable, object, generated source,
WAV and raw trace after each run; removal is recorded in each successful
receipt. The interrupted build's identified owned workspace was separately
removed and verified. No commit, push, installation, device access, source
fallback or child investigator was used. Native producer integration,
44.1 kHz initial-ring causality, complete Character lifecycle and whole-patch
parity remain separate open work.
