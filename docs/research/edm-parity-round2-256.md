# EDM parity investigation: second 256-preset round

All **256 new preset investigators** completed, one per EDM slot. Independent
root checks passed assignments, identities, result/report/measurement hashes,
raw controls, available numerical observations, all 256 original input and
reference-audio hashes, and all eight resource hashes. There are **249 distinct
control/reference pairs**: seven duplicate pairs each have their own investigator
but do not count as independent corroboration. The [next priorities](edm-parity-round2-priorities.md)
separate measured defects from source hypotheses. Per-preset identities, findings,
confidence and report hashes are in the [coverage index](edm-parity-round2-256.json).

This round uses frozen baseline `f8ab7fe4c243ee1261c2a1ad701f8c83887305ad`.
Workers reviewed verified measurements and source; original baseline recordings
were reused honestly, rather than represented as new worker captures. Central
follow-ups ran fresh calibrated OsTIrus software references with actual 512-value
readbacks, two MMU mappings and zero emulator faults. No physical TI2 equivalence
is claimed. Primary audio remains unfitted and unnormalized at offset zero.

## Corrections and independent controls

The measured source was prepared in `virion-edm-round2-serial-correction`, branch
`codex/edm-round2-serial-correction`. The source and reports are now being integrated into main at the user’s request;
the Unison runtime experiment remains excluded.
The [combined runtime/test patch](edm-round2-joint-final.patch) applies cleanly to
the frozen base. The immutable serial-only patch is preserved separately.

| Branch | Measured result | Current limit |
| --- | --- | --- |
| Ordinary Serial4 balance, saturation Off | Independent 24-cell held-level maximum error 0.079333 dB against 0.15 dB target; training errors previously reached 46.384 dB | Analog, Serial6, other saturation and original dynamic-history law excluded |
| Ordinary Classic Simple/2:1 delay | Independent 16 send cells pass (max 0.002461 dB); 24 feedback cells pass (max 0.000498 dB); mono ingress, half-period right tap, shared feedback and send response corrected | Four raw 1 boundary RMS cells still fail by about 0.183 dB; color/modulation/full-patch parity unresolved |
| Free-phase N2–4 Unison research | Existing recovered taper can reduce large level deficiencies and several delay regressions | Preserved opt-in only: nine new full-bank rail slots and other regressions need connected-stage recovery |

The serial-only full bank changes 16 presets: 11 held-spectrum improvements and
five regressions, without new near-full-scale presets. Delay regressions were
investigated, rather than used to discard independently supported topology.

The final **serial-plus-delay candidate** changes 73 of 256 primary captures;
183 are byte-identical to baseline. Held-spectrum error improves in **31**,
worsens in **40**, and is unchanged in two changed-tail cases. All 36 previously
railed presets remain represented, with **no newly railed presets**. These mixed
results do not establish an overall sonic win or complete parity. Every attack,
held, release and full result remains retained. The maintained source reproduces
all 256 tested prototype outputs exactly.

## Cascading regressions investigated

- **Unison/source dependency:** several delay regressions improve with U1 controls
  or with the separately preserved Unison research change. The latter raises
  Beam KS singleton rail indicators from 2,472 to 41,549; it remains unpromoted.
- **Pheonix modern Rate Reducer:** active selector 18 falls through to generic tanh.
  Removing two Drive routes changes native level by 21.368 dB where the original
  changes less than 1 dB. Static intensity endpoints also behave differently.
  This is a connected algorithm/control defect; old selector 9 is not a proven
  substitute. Pheonix 116/246 are duplicate evidence. An inactive Mix, such as
  preset 215's static setting, prevents a blanket diagnosis from selector 18 alone.
- **OverdrveQR Wave Shaper:** native DC around -0.01006 already appears with
  isolated distortion, versus original around +0.000183. EQ alone is a null;
  this precedes delay and is not fixed with a wet-level adjustment.
- **Upstream output-highpass idle state:** an audio-exact native observer records
  zero ingress but -258 output words. The original dry endpoint is silent.
  This explains the low-feedback RMS floor, while original idle/reset context
  remains unmeasured. Primary boundary failures remain failures; a supplementary
  variance decomposition does not replace acceptance or justify a reset guess.
- **Beam KS EQ/headroom:** isolated EQ creates a rail boundary from an unclipped
  dry source. That does not prove the corrected EQ is wrong; the large source
  spectral mismatch and downstream operating point remain separate questions.

No gain fitting, limiter, preset exception, relaxed threshold or automatic
candidate rejection hides these findings. Hypotheses, source-proven dispatch
coverage and measured causal controls remain distinct. In particular, a universal
8-lane original allocator limit was not established; the stock emulator handover
caveat depends on profile and allocator history. Factory 196/222/234/240 Tape
families are outside the Classic delay correction. Classic-forced pulse cases
seeded with 196's clock are characterization, not proof about its factory family.

## Verification and retained limits

Full native tests, allocation checks and ASan/UBSan pass. Native, ARM32 and ARM64
plugin builds and the full wrapper completed with zero failures. Resource-backed
checks passed all 256 factory states, patches and note-on audio, Engine Thread,
native-rate and adapter checks. Native and compact host round-trips re-saved
byte-identically. The 605 native fields, 451 editable bindings and 5728 internal
values remain unchanged; compact host advertises 4009 slots with 2286 bound.

Both host tests had 18 passed checks and three clipping warnings; compact also
reported 1,723 intentionally reserved empty-name slots. A fresh SDK build using
frozen baseline DSP headers produced identical main-pass audio and the same
three clipping warnings. The existing clipping is retained, not waived or fixed.
Both validators reported zero errors and zero warnings. No quiet CPU comparison,
MPC deadline qualification, physical TI2 acceptance or device action occurred.

Detailed source/control results are in the [serial-balance](edm-round2-serial-balance.md)
and [Classic-delay](edm-round2-classic-delay.md) reports. The
[predeclared protocol](edm-round2-protocol.md) records the experiment amendments. The private campaign keeps
all scalar regressions, readback/fault diagnostics, commands, hashes, individual
reports and duplicate-aware cascade matrix. Completed renders, copied prototype
headers/executables, build caches, temporary fixture/resource copies and the
unpublished wrapper bundle were removed after evidence retention. Historical
capture commands name deleted scratch paths and require rebuilding from source.
Original references/resources, protected DSP Lab environment and release/rollback
packages remain untouched. The study itself did not publish or deploy a plugin. The subsequent user-authorized
main integration includes the tested serial/Classic-delay changes and these reports;
it does not install or restart anything.
