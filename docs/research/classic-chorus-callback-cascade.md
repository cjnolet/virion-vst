# Recovered Chorus composition: supported reuse, exposed cascades

Current local status: callback-v2, P1 and P2 are now integrated into the working
tree together with the separately studied Cabinet placement. Actual Makefile
effect, Classic, BP and joint composition tests pass, including a sanitized
joint test. Final combined-bank qualification is still pending. References
below to isolated or unactivated candidates describe their study stages; this
does not imply a main merge, release, installation or complete parity result.

The studied candidate reuses the existing ordinary imported Classic
Chorus helper at the Expanded Chorus slot, with the same resource, import,
research and waveform guards. No new gain or coefficients are fitted. Its
three control carriers now track the imported Classic family while the audio
consumer is ineligible; recovered audio, ring admission and phase remain dormant
there. This fixes a control-state gap found while qualifying the composition.

The first candidate passes its core tests but fails a compatibility fixture:
two purported opt-out cases actually enter the newly supported waveform during
automation. Its observed pre-entry carrier mismatch is a separate real defect.
That failed attempt is retained. The second candidate corrects carrier ownership,
retains all 190 cold compatibility cases and keeps the original feature-entry
sequences as separate positive fixtures. Optimized and sanitizer builds pass
48 paired compositions, exact carrier states before/at entry, signed24 ring-write
endpoints, reset/tails, stage ordering and allocation checks. All 37,355,520 guard
bytes match the old source. Historical fallback phase differences remain
diagnostics; they are not erased by target snapping.

The subsequent 20-render comparison runs ten exact current-source baseline
anchors before ten candidates, using the same V6 resources, geometry, tempo and
complete controls. Eight outputs change. Both Mix-zero controls, Chippy7 and
VerbPad, remain exactly unchanged. All regional outcomes remain in the
[80-row scalar report](../validation/classic-chorus-callback20.csv).

| Preset | Full level gap before → candidate, dB | PCM24 near-rails before → candidate |
| --- | ---: | ---: |
| PressureKS | −5.985 → −0.670 | 1,681 → 18,529 |
| BassLeadBB | +0.130 → +0.085 | 32 → 32 |
| E.D.M UXS | +2.261 → +3.454 | 10 → 115 |
| CXS SQ2 | +0.135 → +0.383 | 310 → 422 |
| Sadness | −14.441 → −12.846 | 0 → 0 |
| 7th Sin QR | −16.302 → −15.616 | 0 → 0 |
| Lift UXS | −13.432 → −12.672 | 0 → 0 |
| Thalium | −3.750 → −3.852 | 0 → 0 |

Level gaps are native minus retained original PCM24 regional RMS, with no fitting.
Pressure's original context contains 6,704 near-rails; this prototype overshoots
that count. Pressure's held rails also rise from 1,565 to 15,444 and its tail
from zero to twenty. These outcomes prevent treating the prototype as an
accepted whole-chain correction. They do not invalidate the independently
supported Chorus contract or justify gain compensation.

Two connected source questions are retained for separate investigation. The
maintained original MAIN plan executes the literal EQ/Phaser subchain before
Chorus, whereas the current Expanded path places Phaser after it. The recovered
word Chorus also transfers its mixed output through signed24 arithmetic; the
floating helper bounds ring writes but returns an unbounded mix. Original slot
ownership and the native/word boundary must be qualified independently before
changing either. A generic output limiter is not a substitute for that work.

All twenty capture workspaces and both renderers were removed after retaining
source, scalar results, failures and provenance. No reference renders, device
operation, timing, main push or installation occurred. The locally applied BP
and A104 corrections remain separate from this prototype.

## Phaser placement factor (P1)

The authenticated MAIN plan calls its EQ/Phaser wrapper before Chorus. The
isolated P1 factor moves the same optional Phaser operation to that position
only for the recovered Expanded imported Classic path. It does not change
coefficients, gain or admission. An unavailable required Phaser remains a
failure; an identity callback is a different, valid control.

Optimized and sanitizer tests pass the noncommuting order, exactly-once,
Mix-zero, reset and allocation checks, the 48 recovered-Chorus compositions,
and all 190 audible-Phaser compatibility cases (37,355,520 exact bytes).
The subsequent twenty renders first reproduce all ten callback-v2 anchors,
then render the P1 candidates. Five change and five remain exact.

PressureKS near-rails increase from 18,529 to 19,693 (held: 15,444 to 16,753),
while its full level deficit changes from 0.670 to 0.661 dB. CXS SQ2 near-rails
decrease from 422 to 261 and its level excess from 0.383 to 0.340 dB. BassLeadBB
retains 32 near-rails; E.D.M UXS retains its exact audio and 115 near-rails.
Sadness and Lift improve only slightly; 7th Sin, Thalium and both Mix-zero
controls remain exact. The complete
[80 regional rows](../validation/classic-chorus-p1-factor20.csv) retain every
outcome, including startup and tails.

This result supports retaining the original-order correction for further
joint investigation, not activating it as a completed clipping fix. The next
isolated factor tests the existing output high-pass operation after Chorus,
as in MAIN. All P1 audio, workspaces and renderers were removed after the
independent provenance and cleanup audit. No new reference audio was rendered.

## Output high-pass placement factor (P2)

MAIN's existing output high-pass follows Chorus. P2 suppresses its two earlier
insert call sites and executes that same operation once after Chorus for the
recovered Expanded imported Classic family. The existing Type5 deferral remains
intact outside this family. No high-pass coefficient, gain or Chorus arithmetic
changes. The guard intentionally covers Chorus Mix zero: this is the placement
of a shared stage, not admission of wet Chorus.

Three unit builds and six optimized/sanitizer launches pass actual high-pass
order/count, Rectifier7, type13, Type5, Mix-zero, identity and failure controls.
All 194 compatibility cases (38,141,952 bytes) remain exact to P1. The twenty
full-preset renders reproduce all ten P1 anchors before running ten candidates;
all ten candidates change. All receipts, full-control probes and cleanup were
independently audited. The
[80 regional rows](../validation/classic-chorus-p2-factor20.csv) include:

| Preset | Full level gap P1 → P2, dB | PCM24 near-rails P1 → P2 |
| --- | ---: | ---: |
| PressureKS | −0.661 → −1.238 | 19,693 → 1,211 |
| BassLeadBB | +0.085 → +0.096 | 32 → 33 |
| E.D.M UXS | +3.454 → +3.455 | 115 → 123 |
| CXS SQ2 | +0.340 → +0.081 | 261 → 391 |
| Sadness | −12.846 → −12.846 | 0 → 0 |
| 7th Sin QR | −15.616 → −15.617 | 0 → 0 |
| Lift UXS | −12.635 → −12.639 | 0 → 0 |
| Thalium | −3.852 → −4.620 | 0 → 0 |

Pressure's held near-rails fall from 16,753 to 1,080. CXS's improved full-window
level hides a worse tail deficit, from 2.073 to 4.419 dB. Thalium's held deficit
increases to 4.764 dB. Chippy7 and VerbPad change slightly even at Chorus Mix
zero, consistent with the shared-stage placement intervention. These are
retained outcomes, not exclusions or gain-compensation targets.

P2 remains an isolated candidate. Its substantial Pressure improvement does
not resolve the remaining Chorus arithmetic, Cabinet placement or quiet-source
questions, and fewer near-rails alone do not establish original sonic parity.
All twenty audio workspaces and both renderers were removed; there was no new
reference capture, hardware timing, installation or production activation.

The combined callback-v2/P1/P2 source is retained as a reproducible
[unactivated patch](classic-chorus-v2-p1-p2-candidate.patch), with exact before
and candidate header hashes in its
[source binding](../validation/classic-chorus-v2-p1-p2-candidate.json).
It excludes the separate output-store and Cabinet experiments.

## Signed24 output-store factor (S1)

The separate [S1 patch](classic-chorus-s1-candidate.patch) floors and saturates
only the selected Expanded imported Classic output to a signed24 word, then
returns its Q23 normalized value. The helper's input, feedback ring, weights,
gain, delay, phase and P2 high-pass bridge remain unchanged. It uses the new
DSP Lab `normalizedToWordFloor<24>` development API; it is not a global limiter
or an audible factor-two gain. The API requires publication and an installed
immutable consumer pin before production integration. S1 remains isolated
while the level investigation proceeds.

The old P2 source fails the actual consumer's negative-fractional-word witness.
S1 optimized and sanitizer builds pass independent signed-rational/MAC oracles,
48 exact pre-store composition pairs with expected stored-word outputs, reset,
order and allocation checks. The four former raw-equality assumptions are
retained as explicit negative controls. Actual NaN/infinity consumer fixtures
must be classified invalid before the numeric API's defined zero conversion
could mask them. Both 194-case compatibility streams retain 38,141,952 exact
bytes.

The twenty-capture factor first reproduces all ten P2 WAV/raw/control anchors
with a read-only finite observer, establishing its transparency. All candidate
control, finite and visit-clock checks pass. Eight active outputs change at
rounding precision; the two Mix-zero outputs remain exact. Every regional
near-rail count is unchanged. Pressure remains at 1,211 full near-rails, CXS at
391, E.D.M at 123 and BassLead at 33. Maximum absolute raw RMS changes are
0.000000525 dB full-window and 0.00640 dB in the tail. The
[80 regional rows](../validation/classic-chorus-s1-factor20.csv) retain all changes.

This supports an explicit producer word-store contract, not a cure for quiet
or clipped presets: the P2 high-pass bridge already bounds and converts Q23.
It does not justify further amplification or invalidate the supported chain
ordering. No reference audio, fitting, device action or timing comparison was
performed. All twenty capture workspaces, sixty audio/event paths, both
renderers and the isolated package environment are removed. The root-owned
development wheel remains an active input for the ongoing integration tests.
