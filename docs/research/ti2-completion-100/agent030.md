# Agent030: original filter callback source words

Actual investigator `/root/agent030_filter_word_routing`, exclusive slot-a.
Baseline staged tree `d7a309134c193f6597df7e44b4f843dda614c5cb` is preserved.
Only the new routing header, original checker, native test, descriptor recovery
script and this report belong to this change. Engine, existing floating filter
entrypoints, shared DSP, controls/schema, build and effects are unchanged.

`ti2_filter_routing_words.hpp` now supplies actual integer source callbacks for
Serial4, Serial6, Parallel4 and Split. It returns literal final callback X/Y
words, without native-output rescaling, floating weights, a fitted gain or a
fallback filter model. This is a qualified component/source-word producer;
complete Engine filter graph and full-patch parity remain unqualified.

## Original descriptors and control words

`research/check_filter_routing_words.py` reconstructs the original private loader
with DSP Lab and asserts all raw53 callback/profile rows, the three setter stores
and A2C/A2D indirect dispatch. The selected rows are:

| raw53 & 3 | First callback | Second callback | X/Y profile |
| --- | --- | --- | --- |
| 0 Serial4 | A92 | AF1 | B3A..B3C |
| 1 Serial6 | AC5 | AF1 | B3A..B3C |
| 2 Parallel4 | A91 | B2B | B3D..B3F |
| 3 Split | 50201 | 5021D | B40..B42 |

`rawMixControls` composes the existing original 1BD/1C7 raw endpoint expansion
and signed private balance interpolation with the exact 9C3..9CD profile MACs.
It retains both Y46ACE (source callback control) and Y0 (upstream F2 coefficient
multiplier). These are original signed words, not normalized mixer gains.
Raw Balance coordinate and Y46ACE are different values; passing the former as
the latter changes the selected serial callback and its signal graph. Profiles
and balance tables remain caller-provided private resources, never embedded.

## Source callbacks and state contracts

`processFirst` consumes caller-supplied original B30..B34 coefficients, the
original first-stage Y:E multiplier for Serial6, physical first-filter Y history
cells, and the actual original X/Y source vectors. A92/A91 filters Y into X and
preserves Y. Its input/output pairs have reversed physical age order. AC5 scales
the three first-section feedforward coefficients through the original A2E
transfers, runs that section then the unscaled second section, and preserves the
six shared input/intermediate/output history cells. Split50201 filters only X
with four Y history cells; these are not Y source words.

`processSecond` consumes actual generated coefficients, Y46ACE, four physical X
history cells, and the original first-filter X/ingress Y vectors. It implements:

- AF1 source >= 0x7FF000 -> 5019B: scale X through two original Q23 products;
  skip F2 and preserve every F2 history word.
- Positive source -> 501AA: filter X, store rounded/saturated feedback state,
  then add the scaled original X tap to the still-wide rounded accumulator
  before the final source transfer. Saturating the biquad first and then adding
  a floating tap is incorrect.
- Negative source -> 501D6: construct the two original half-weight words, mix
  X/Y in SR11 scaling and filter that mixture into X. The parallel move at
  501F7/501F8 stores the preceding filtered word while the ALU begins the next
  premix. It is **not a post-filter crossfade**. Y remains unchanged.
- Zero source -> AFC: optimized paired biquad, with the reversed physical input
  and output history pairs. The API preserves raw physical cells when controls
  enter/leave this branch rather than silently normalizing/resetting them.
- Parallel4 B2B: filter Y and add the original X tap after MACR in SR11 scaling,
  preserving the unclamped rounded accumulator for that final addition.
- Split5021D: ordinary SR0, not SR11. Round the complete recurrence at Q23,
  double that rounded accumulator, then transfer it into feedback state and X.
  Independently store original X * source at Q23 into Y. Replacing this with
  the 50201 Q22 kernel or treating Y as history storage is incorrect.

Arithmetic uses DSP Lab's maintained fixed filters and wide rounding/floor/
saturation helpers. Source coefficients, descriptor interpretation and graph
ordering are Virion-specific. All accepted samples, coefficients and histories
are signed24; vectors are separate, nonoverlapping, even lengths4..128. State
and inputs are validated before mutation; calls allocate no memory. Original
F1 Y storage and F2 X storage must remain independent and persistent. The API
admits no odd-vector or two-word circular source graph.

## Qualification and limits

The final original OsTIrus interpreter run uses one successful MMU mapping,
no mapping fallback and no emulator faults. Seed300057 checks 32,768 original
callback vectors: 16,384 independent F2 callbacks, 8,192 F1 callbacks, then those
8,192 actual F1 vectors continued through original F2. The continued cases retain
F2 physical history while Balance crosses negative/zero/positive and skip-threshold
boundaries. Cases include sample/coefficient rails, recurrent histories, all even
sizes4..128, circular source wrap and power-of-two source partitions. Chained
callbacks also check original R6/M6 restore. All X/Y vector words and physical
history cells match exactly. Another24,960 raw Balance/profile cases cover every
integer control and fractional raw controls for serial, parallel and Split.
Total4,531,344 compared words, max word error0.

Native O2 and UBSan tests pass with Wall/Wextra/Werror/pedantic. They check F2
skip history preservation, invalid-state atomicity, Split ordinary-SR tie behavior,
accumulator saturation order and physical first-filter histories. No full audio,
MPC/device, production Engine timing or whole-instrument fidelity is claimed.

The isolated serial two-word experiment with M6=1/N6=2 failed, although linear
128-word source-ring cases of length2 passed. Its receipt is retained, and the
public API excludes length2. Early component runs had sandbox shm_open failure
and used the emulator fallback; these are exploratory only. The final receipt
has successful MMU qualification. An initial negative-branch interpretation
misread parallel move timing; source tracing corrected it before qualification.
A Split attempt incorrectly assumed SR11; original instructions show no such
mode change and ordinary-SR arithmetic is now independently checked. These
failures were retained rather than turned into approximate runtime branches.
Concrete exploratory failures were Split test3 X=1921572 versus erroneous
3843146 under SR11, zero-branch test21 X=-3473927 versus erroneous -8388608
before physical history reversal, and the first negative branch with an
incorrect N6=1. Correct original N6=2 and the parallel-move prefetch timing
resolved that harness error; none of these are final tolerance exceptions.

The authentic source caller installs N6=2 at56404/5642B;530E1 installs the
span mask, and530EE restores N6=2 for later partitions. There is no low-count
filter substitute in56446/5644E. P56268..56271 clamps the maximum span
exponent to at least2. P530C4 takes the minimum of this limit and the total
exponent copied from Y20 at563FF. Therefore two-word reachability still depends
on the authentic Y20 producer; the existing graph-layout API also requires
exponents>=2. This dependency was sent directly to029/root; the failed synthetic
two-word case is not counted closed or declared unreachable.

Upstream work is explicit: P938/P98D control/coefficient generation through A05
and A2C, descriptor continuation at A2D, actual saturation bodies and their X/Y
routing, oscillator ingress/cadence and model-specific coefficients remain
outside this header. The high-saturation4FFD2 path invokes5013A and selects
output patch sites; its Split exchange at50179/50184 is already separately
recovered by agent024 but is not implicitly applied here. Engine must bind
actual admitted coefficients, physical state and source context before declaring
this a complete original filter graph. Existing floating helpers remain legacy
adapters and do not establish this admission. Agent029 was notified directly.

Private scalar receipts, original input/source hashes, exact compiler/run recipes,
the descriptor recovery receipt and failure evidence are retained under campaign
root `private/ti2-completion-100/agent030/`. Firmware, extracted tables and audio
are not committed. DSP Lab `audio_workspace()` owns all generated binaries and
private control resources; the final receipt verifies removal. Owned disposable
template/bytecode files were removed. The maintained sources and exported patch
remain for integration.
