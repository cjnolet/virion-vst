# Classic delay correction and connected regressions

This isolated round 2 candidate corrects the ordinary imported Classic Simple
and 2:1 fallback path. It uses the stereo arithmetic mean as the send, shares the
full-period feedback history, reads the 2:1 right tap at half that period, maps
the retained feedback carrier to raw/128, and shares the already recovered
Simple send curve with 2:1. The original saved controls and schema stay intact.
Native-authored, Expanded, research, explicitly routed delay, other modes and
other families retain their paths. No extra gain or limiter is introduced.

This is not a full-preset parity claim or a release promotion. The full bank has
more spectral regressions than improvements; the measured correction and each
connected defect remain separate findings. Source base is
`f8ab7fe4c243ee1261c2a1ad701f8c83887305ad`. Reference is stock calibrated
OsTIrus TI 2 software with the user's local resources, not physical TI 2 hardware.

## Static control evidence

Authored fixed-phase sine pulses use note 69/velocity 100, on 24576/off 25088,
48 kHz, block 256 and 288000 frames. Clock settings come from presets 196/204;
family 266 is explicitly forced to Classic 0. Actual factory 196 is Tape 1 and
remains outside this correction. All new references require actual 512-control
readback, two MMU mappings and zero emulator faults. Metrics use offset 0 and
unmodified audio, without normalization or fitted gain/delay/phase.

Independent send heldouts 19/55/95/123, both modes and clocks, pass the unchanged
0.15 dB response target in all 16 cells; maximum error 0.002461 dB. Independent
feedback heldouts 19/71/111, pans 24/104, both modes/clocks, pass all 24 cells;
maximum Echo 2/1 response error 0.000498 dB. Boundary 127 agrees within 0.000134 dB.
Reference echo progression supports mono ingress and a common long-period
feedback loop, rather than the earlier independent-channel hypothesis.

Four boundary raw 1 cells FAIL the primary target by 0.18278–0.18294 dB. An
observer reproduces the unobserved native audio exactly and locates a−258 word
output-highpass limit cycle with zero ingress, before delay. This floor exists
in the dry baseline at−90.2414 dBFS where the original output is silent. A
supplementary E[x²]−E[x]² decomposition reduces the feedback response difference
to<0.000196 dB, but does not replace any primary failure or change acceptance.
The existing direct original-primitive comparator validates the recurrence;
original idle/bypass/reset context is still unmeasured. Do not reset or alter
that filter from this evidence alone.

Classic original output is byte-identical for tape-bandwidth 273=0/127 at both
modes/clocks. Admitting the broader research delay exposed its erroneous tape
bandwidth filtering of Classic; the final candidate stays in the narrower
existing fallback and avoids that unrelated processor. Tape positive controls
were almost muted and remain inconclusive. The Tape feedback alias's 200% text
is not evidence about Classic feedback. Original/old-role replays retain exact
PCM hashes. The initial modulation-depth mapping mistake is preserved as a
pilot, not relabeled as a valid static control.

The dry pulse also has an upstream−0.5172 dB energy discrepancy. Its cause is
unresolved; it is not compensated in delay and is not labeled an envelope bug.

## Full bank and cascading investigations

Fresh 256-preset captures of final maintained code exactly reproduce all 256
prototype outputs. Against serial-only,62 presets change,194 remain byte-identical;
23 held-spectrum errors improve,37 worsen and two are unchanged in that window.
There are no newly railed presets. Against the original frozen baseline, the
combined serial+delay candidate changes 73 presets:31 held-spectrum improvements,
40 regressions and two equalheld. All regions and raw failures are retained in
the accompanying scalar report. These counts do not constitute sonic parity.

Forty-eight fresh singleton controls isolate factory/delayoff/isolateddelay,
neutraldepth+color, neutraldelay with U 1+ARPoff, and allFXoff for eight distinct
presets. All 16 delayoff/FXoff nulls are exact. Factory 196 is exact in all six
conditions. Illustrative held-spectrum errors in dB:

| Preset/context | Serial-only | Corrected delay |
| --- | ---: | ---: |
| Minoris LD 228, factory |17.552|21.355|
| Minoris LD 228, neutral U 1/ARPoff |11.997|10.459|
| Freaks KS 72, isolated delay |14.474|17.395|
| Freaks KS 72, neutral U 1/ARPoff |14.466|14.210|
| PhatBassBB 86, isolated delay |12.409|14.554|
| PhatBassBB 86, neutral U 1/ARPoff |11.418|11.133|
| OverdrveQR 206, factory |5.982|7.490|
| OverdrveQR 206, isolated delay |14.880|11.786|
| A-Bass UXS 204, factory |9.616|6.607|

A further 48 replays add the separately preserved free-phaseN 2..4 Unison research
change without promoting it. All 48 original and 144 old-native hashes repeat.
It improves factory 228 from 21.355 to 15.648,72 from 17.768 to 14.049,86 from 14.476 to 11.615.
However Beam KS 42 rail indicators rise 2472→41549. Thus Unison/source and connected
FX require continued diagnosis. Do not discard supported delay behavior from
aggregate regression, and do not enable the Unison experiment from these wins.

Modern Rate Reducer 18 is a separate concrete selector-coverage defect: current
LegacyDistortion excludes 18 and selects generic normalized tanh. It is not old
Rate Reducer 9. Pheonix 116/246 are duplicate evidence, not two independent tests.
No algorithm substitution or gain compensation has been made.

## Verification and remaining limits

The new regression test fails the frozen baseline and passes the candidate. It
checks literal mono/2:1 taps, raw 64 feedback, common send curve, anti-phase null,
native defaults, inactive bandwidth, zero send, allocation-free processing and
held Simple→2:1 history.318 out-of-scope standalone profile/family/mode cases
remain byte-identical, including held send/tempo changes. Full native tests and
ASan/UBSan pass. The complete wrapper also passed for native, ARM32 and ARM64. Both host tests
completed with 18 passed checks and zero failures; compact state restored all
4,009 slots and re-saved byte-identically. Native host had three clipping
warnings; compact host had those same three plus 1,723 intentionally reserved
empty-slot warnings. An independently built frozen-header SDK baseline produced
the EXACT same main-pass audio and clipping warnings. The clipping is retained
as existing behavior, not waived or called fixed. Both validators reported
zero errors and zero warnings. Resource-backed checks passed all 256 factory
states, native patches and note-on audio, plus Engine Thread and native-rate
checks. The 605 native fields, 451 editable bindings and 5,728 internal values
are unchanged. This is desktop/build qualification, not physical TI2/MPC
sonic or deadline acceptance.

No main push, package release, device installation/restart, physical TI 2
acceptance or CPU-speed claim is part of this round. Color/modulation, free-time
calibration, upstream amplitude/idle behavior and complete FX topology remain
unresolved. Primary metrics, failed hypotheses and controls stay unchanged.

## Further localization of the connected FX defects

Thirty additional readback-verified static FX controls distinguish the causes.
In OverdrveQR 206, isolated Wave Shaper 4 already produces native held DC
−0.0100556, compared with original +0.0001829. FX off is about −4.4e−7;
EQ alone matches FX off and EQ plus distortion matches distortion alone.
This localizes a source/distortion operating-point problem before delay,
without establishing the exact missing Wave Shaper transfer or state law.

Beam KS 42 has no rail indicators dry, 1,042 with isolated static EQ, 1,044
with EQ plus distortion, and 2,472 in the factory singleton. This locates a
headroom boundary; it does not prove the newly enabled EQ itself is wrong.
The large source spectral discrepancy and original EQ response remain relevant.

Eight further Pheonix 116 controls isolate its two destination-95 Drive routes.
Factory reference/native held levels are −20.511/−10.453 dBFS. Removing both
routes changes them to −19.844/−31.821 dBFS: native gains 21.368 dB from those
routes where original changes −0.667 dB. With routes disabled, raw intensity
0→127 changes original −19.844→−23.267 dBFS, but native −31.821→−9.805 dBFS.
Thus the active selector-18 generic distortion fallback and Drive behavior are
a concrete connected cause of the factory excess. Actual modern Rate Reducer
18 processing remains to be recovered; neither old selector 9 nor a gain patch
is justified. Selector 18 by itself is not enough to diagnose a preset: a zero
Mix, such as preset 215's static raw 328, can make it inactive unless modulated.
All raw controls, undefined metrics, rails and failed hypotheses remain retained.

## Reproduction and cleanup

The tested runtime and regression test are preserved in the maintained source
worktree and `edm-round2-joint-final.patch` in the campaign checkout. The patch
applies cleanly to the frozen base. Completed prototype header copies, executables,
render workspaces and build caches are removed after hashes, commands, scalar
failures and logs are retained. Historical capture argv therefore name deleted
scratch paths; rebuild from the retained sources and patches. Original references,
resources, release/rollback packages and the protected DSP Lab interpreter remain
untouched. No plugin package is published or installed.

## Subsequent main integration

The user requested publication of the tested serial/Classic-delay source changes
and these bounded findings. Unison experiments remain outside the runtime changes.
All historical regressions and remaining parity limitations above are retained;
this integration does not install or restart a device.
