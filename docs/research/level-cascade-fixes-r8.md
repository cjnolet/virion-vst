# Continued clipping and quiet-preset investigation

This continuation preserves R7 and adds two narrowly supported runtime
corrections plus an effects-resource build safeguard. It does **not** resolve
all clipped or nearly inaudible presets. No gain normalization, limiting,
preset exceptions, threshold relaxation, installation or hardware claim is
part of this result.

## Corrections

Imported Tape delay previously attenuated its dry contribution with a linear
crossfade. The original Tape raw113 receiver and dry lookup have a unity
plateau through raw96 and a final-quarter fade. The reduced integer law matches
the original executed receiver/lookup for all128 MIDI values and65,536
fractional controls. Continuous native controls interpolate the integer knots.
Both static and selectively modulated imported Tape dispatch use the recovered
dry contribution. Existing wet processing remains approximate; native-authored,
expanded and research paths retain their existing behavior.

On SkyObserve with other effects disabled and EQ flat, its stored Tape mix72
previously produced a full-buffer level deficit of8.019dB. The correction
reduces that deficit to3.941dB. All six original control captures repeat exactly
between the before/after runs. Full-wet Tape still has a7.619dB excess in this
isolated contrast; the dry correction does not repair its wet algorithm.

Imported EQ Mid Gain modulation previously reused the native EQ's48dB span.
The original TI receiver spans32dB, with−16..+16dB bounds, making the old
modulation50% too deep. Frequency and Q were tested separately and retain their
existing scaling. A velocity127/depth+16 control matches a literal+32-raw-step
target in the original; the initially tested+16-step hypothesis fails and is
retained. Held original modulated/direct waveform SNRs are84.58dB for Gain,
94.73dB for Frequency and67.81dB for Q. Corrected native Gain SNR is218.97dB
with zero held-level difference; original Gain level difference is0.000429dB.
Native-authored/research/expanded gain ranges remain unchanged.

The MPC build wrapper also used to overwrite retained effects data whenever
the old geometry-only private fallback existed. It now preserves retained data,
accepts explicit `--ti2-effects`, and uses the fallback only when no effects
resource exists. Six resource-preflight tests pass, including retained/explicit/
fallback precedence. No extracted resources enter Git.

## Whole-preset screen and cascades

The final runtime screen freshly renders all256 EDM and44 eligible user
occurrences at48kHz/block256,262,144frames, with the same chord, stored tempo,
shared-Unison-filter policy and eight-resource V3-room cohort as R7. Original
scalars come from the retained validated baseline. This native replay is not a
new full-patch original waveform comparison. All300 rows complete without
missing output, nonfinite audio or fixture/event hash failures.

| Native screen | Near-rail sample values |
| --- | ---: |
| R7 final room correction |64,774|
| Tape dry correction alone |65,031|
| Tape plus corrected EQ gain depth |64,714|
| Retained original |36,284|

Tape changes23 outputs; EQ gain depth changes two more. CYCLE falls from317
rails to0, and its full-buffer level excess falls from8.286dB to2.539dB.
Shaven changes slightly. Remaining unused/inactive depth routes are not counted
as audible corrections.

The Tape correction exposes257 additional rails: Osyth MI+22, Mini UXS+1,
CXS BASS11+230 and CXS Vintag+4. All were investigated with fresh matched
original controls, stock Unison and explicit readback/fault gates:

| Preset | Native stock rails | Delay-off rails | Flat-EQ rails |
| --- | ---: | ---: | ---: |
| Osyth MI |22|115|0|
| Mini UXS |1|1|0|
| CXS BASS11 |408|408|0|
| CXS Vintag |4|4|0|

Thus the corrected dry law reveals a connected source/EQ excess; suppressing
the correction would mask it. CXS Vintag's original has135 stock rails, so its
four native rails are also not evidence of uniformly excessive native output.
Each raw comparison remains retained. EQ flattening locates a dependency and
is an experiment, never a preset workaround.

## Separate Phaser-resource candidate

The eight-resource corpus lacks the optional recovered Phaser resource and
uses its approximate fallback. An explicitly declared ninth resource was
tested separately, without changing any default resource or copying it into
shipping Content. No new Phaser implementation is claimed here.

ES Perc Ar's full-buffer deficit improves from20.115dB to6.493dB. 3RD RUMBLE
falls from11,139 rails to6,681. Across a complete300-preset screen,85 outputs
change and60 improve in absolute full-buffer level error. Total rails rise
from65,031 to70,703, however, including two PressureKS occurrences and CXS SQ2.
This screen precedes the final EQ gain-depth correction and remains a separate
cohort; it is not represented as the final joint runtime screen.

The Phaser candidate is retained rather than discarded on that aggregate.
Additional matched controls show PressureKS has16,173 native rails even with
Phaser off (original4,691), while flat EQ reduces the resource-backed stock
case to9 (original0). CXS SQ2 has4,968 native rails with Phaser off
(original19), while flat EQ eliminates them in both. These locate substantial
connected source/EQ/headroom errors. Original Phaser float-domain ingress,
phase/lifecycle and complete-preset acceptance remain open; this resource
candidate has not been promoted or packaged.

## Other causal findings retained

- Dry mono/side controls on BloopChat and SkyObserve do not support simple
  mono cancellation as the primary BloopChat room deficit. Stock/fixed-phase/
  singleton/zero-detune/zero-spread arms remain available separately.
- Original-dry-input room predictions are much closer in level than complete
  native BloopChat. All tested domains still fail raw waveform acceptance;
  changing their linear gain domain cannot repair that mismatch.
- CLASSICARP's dedicated-LFO/EQ route accounts for most of its quietness.
  Removing dedicated routes in the authored-EQ/dry control changes native
  full RMS from−41.54 to−19.64dBFS; the original changes only from−21.08 to
  −21.29dBFS. A qualified read-only snapshot confirms that its original
  assigned LFO changes live EQ frequency, with different coordinates on the
  two original DSPs. This is not evidence to disable the route. Free-running
  phase/clock ownership and receiver history need further recovery.
- With ARP/FX disabled and a flat amplitude gate, ES Perc Ar's dry source is
  within0.1dB of the original. Its source is not fixed by arbitrary amplification.
- A separate recovered original-word EQ diagnostic matches CLASSICARP's static
  EQ at62.09dB raw SNR/0.000482dB level difference in its direct normalized
  domain. The clipping-preset predictions fail their waveform gates and show
  domain-dependent headroom. No speculative EQ word bridge was integrated.
  Its first compile attempt used an insufficient shared-header pin; that failure
  is retained. The corrected diagnostic uses the component's separate declared
  pin without upgrading the main runtime dependency.

## Validation and retention

The [R8 scalar record](../validation/level-cascade-fixes-r8.json) indexes proofs,
all300 final rows, regressions and source hashes. Focused EQ, native-path range
preservation, imported bounds, Tape dispatch,173 effects variants, actual-room
lifecycle and ASan/UBSan checks pass. No Patch/schema/parameter or latency change
is introduced. Full MPC SDK/ARM/hardware/listening and CPU qualification are not
claimed for this continuation.

Private recipes, canonical controls and concise scalar receipts are retained
under `private/level-cascade-r8/`. DSP Lab contexts remove generated audio,
diagnostic binaries and header/build scratch; cleanup is verified in receipts.
Original fixtures, firmware, resource cohorts, other worktrees and release/
rollback packages are preserved. No commit, push, install or restart was made.
