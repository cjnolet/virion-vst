# Preset feature activation audit

The acquired EDM and `Virion/Patches` snapshot imports and restores the checked
controls correctly, but selected processing is **not fully active**. This audit
distinguishes data translation, host parameter conversion, runtime admission,
resource availability and actual sound fidelity. Passing one does not prove the
others.

## Scope and method

Frozen production base: `66054f43f453c24c4ce0e44d7bbf2e9f83c841dd`.
The closed acquired snapshot contains 3,584 TI512 messages, including duplicates:
256 EDM and 3,328 User occurrences, 2,891 unique payloads. The actual catalogue
loads 2,902 occurrences: all 256 EDM and 2,646 User. Existing Empty, Input and
Vocoder policies exclude 682 User occurrences. No fresh device inventory was
taken; no native `.virion` files occurred in this acquired corpus.

The probe uses the production parser, importer, catalogue, MPC snapshot mapping,
native serialization and Engine. It independently checks selected raw selectors
and modulation assignments, compares persistent state, checks prepared matrix
route counts and compares imported versus final Engine values. Runtime counters
observe the actual effect bus after 8,192 settling frames at 48 kHz, followed by
256 measured frames of DSP Lab three-tone stimulus. This is an activation probe,
not a complete modulation-response or oscillator-mode fidelity test. Assignments
requiring external input or MIDI gestures are inventoried, not proven by these
tones. Reports retain nonzero unmapped bytes for review; those bytes include
aliases, global controls and nonpublic metadata and are not all audible omissions.

Audit-only hooks are compiled under `VIRION_PRESET_FEATURE_AUDIT`; normal shipping
code has no new processing path, counter or state field. The native bypass test
also exercises all 512 combinations of nine FX bypass switches, sparse preset
round trips and actual wet-work counters. That authored native test does not
substitute for acquired `.virion` files.

## Findings

No checked selector/matrix mapping errors, snapshot differences, native
serialization differences, nonfinite bus output or unexpected wet work occurred.
The following counts describe selected versus observed processing, not TI2
sonic equivalence:

| Module | EDM selected / executed | User selected / executed |
| --- | ---: | ---: |
| EQ | 182 / 182 | 1,082 / 1,082 |
| Distortion | 145 / 145 | 1,123 / 1,123 |
| Delay | 114 / 114 | 1,407 / 1,407 |
| Chorus | 91 / 91 | 1,240 / 1,237 |
| Reverb | 87 / 87 | 1,046 / 1,046 |
| Phaser | 75 / 19 | 920 / 332 |
| Filter Bank | 25 / 19 | 21 / 21 |
| Character | 236 / 3 | 1,939 / 0 |

* **Phaser:** 644 static selections do no wet work. Processing currently requires
  research mode or a legacy-module mask derived from assignments, rather than
  just a selected static wet mix. Qualify static admission independently of
  modulation assignment, including previously silent presets and added CPU cost.
* **Filter Bank:** six EDM selections do no wet work. Carrier modes and BP
  VariSlope already have static admission; other models depend on research or
  assignment admission. Their transfer/control laws need separate qualification.
* **Character:** 2,172 selected occurrences do no observed work. Of these, 2,098
  select Analog Boost and the optional Analog Boost resource is absent. Selector
  zero means Analog Boost, not Off. The other 74 include types 1–7 and 17 Cabinet
  selections; Cabinet has a Distortion topology guard. Types 1–6 are fixed
  profiles that can process at zero Amount; Cabinet is also nonneutral at zero.
  Stereo Widener at zero Amount is neutral. The wet counter does not instrument
  Analog Boost itself, so resource readiness is a separate required check.
* **Chorus:** the three unobserved User cases have exactly zero ingress before
  Chorus. Recovered Classic Chorus intentionally sleeps until nonzero ingress.
  Disabling only upstream Distortion produces nonzero Chorus ingress and wet work
  in all three cases; restoring it returns both counts to zero. This establishes
  an upstream dependency for this probe, not a Chorus admission defect or proof
  that the upstream algorithm is faithful at real preset signal levels.
* **Filter cutoff:** 234 imported F1 carriers above 18,000 Hz are clamped by the
  host parameter range (28 EDM, 206 User). Snapshot equality misses this because
  both normalized expectations and host state clamp. For example, Modern UXS
  imports 20,480 Hz but reaches Engine at 18,000 Hz. Retaining the original
  carrier needs a compatible representation; widening the existing parameter
  would change normalized automation semantics.
* **Modulation:** 13 active User matrix legs select unsupported destination 88.
  All nonzero source codes present in the corpus have a consumer (the check
  includes undefined codes above 39). Its label/meaning remains unconfirmed; inventing a consumer is inappropriate.
  A prepared route count alone does not prove each destination's audible law.
* **External dependencies:** otherwise eligible presets retain Input Follower
  selection (one EDM, four User), direct external Classic FM requests (seven
  User) and Atomizer selection (12 User). These need route/mode-specific review;
  they do not justify a synth-bus approximation or automatic further exclusions.
* **Untranslated velocity controls:** the importer leaves Osc1 Shape Velocity
  (A175), Osc2 Shape Velocity (A176) and Panorama Velocity (A189) unmapped.
  Values differ from the bipolar neutral 64 in respectively 27/214, 29/259 and
  1/42 EDM/User occurrences. These are authored control requests, not proven
  audible changes: waveform/voice applicability and the original transfer law
  still need qualification. Retaining only their bytes in the original SysEx
  does not activate corresponding native behavior. Zero is a nonneutral value
  here; counts include it despite the raw review list recording only nonzero
  unmapped bytes.

The named raw-control review also identifies Control Smooth Mode, Channel Volume,
Balance and Input Ringmodulator among unconsumed addresses. Their Single/Multi,
performance and layout semantics require explicit disposition before treating
them as missing synth controls. OSC3 level/pitch/detune bytes are consumed when
OSC3's applicable mode is selected and can legitimately appear unmapped when it
is not. Category and panel-select bytes are metadata. The existing 654-description
inventory remains unverified as a whole; this audit does not certify every
described TI control or every modulation transfer law.

Other imported/Engine float differences remain in the detailed records. Small
normalized rate, offset and pitch differences are not automatically defects.
The substantive cutoff clamp is counted separately.

## Fix and regression policy

Do not globally enable `effects.expanded` or research models to make counters
green. Keep independent candidates for static admission, missing resources,
unsupported modulation consumers and host-range preservation. Coordinate these
with the DSP campaign's existing ownership before editing production gates.

For a supported admission correction, trace new clipping, level changes or CPU
cost through upstream controls and downstream processing. Preserve the intended
correction and investigate exposed defects using baseline/candidate controls;
do not discard it just because an aggregate score worsens. Equally, executing an
unqualified approximation is not proof of a correct TI2 implementation. Keep
activation, sonic fidelity, compatibility and release decisions separate.

## Reproduce

Install this consumer's pinned DSP Lab tooling. Supply a closed corpus manifest,
resource manifest and an explicit compiler argv JSON (compiler plus flags and
Virion, DSP Lab and MPC SDK include paths). Paths are local inputs, not repository
defaults:

```sh
python comparison/preset_feature_audit.py \
  --manifest /absolute/path/to/corpus-manifest.json \
  --resources /absolute/path/to/shipping-resources.json \
  --compiler /absolute/path/to/compiler.json \
  --output /absolute/path/to/new-audit
```

The output directory must be new. `--limit N` is an explicitly partial pilot.
Default success means checked mapping/state and finite output pass, **not** full
feature coverage. Use `--require-fully-active` to also fail for selected but
unobserved processing, unsupported matrix routes or material carrier clamps.
Review zero-input and resource-dependent cases rather than treating that stricter
status as a diagnosis. The DSP Lab workspace removes generated fixtures and the
probe binary after completion, including failures. No device connection, reference
renderer, install, restart or CPU measurement is part of this command.

Private source payloads and per-User records remain local under
`private/preset-feature-audit/`. The maintained validation summary contains only
aggregate counts and provenance hashes. Full TI2 parity, physical hardware sound,
MPC callback behavior and newly changed device contents were not measured.

Subsequent original-control recovery and candidate fixes are tracked in the
[TI2 control-semantics follow-up](ti2-control-semantics.md). Those later results
do not change this report's frozen baseline.
