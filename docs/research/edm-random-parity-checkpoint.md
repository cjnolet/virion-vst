# EDM and random-preset parity checkpoint

This records the research checkpoint before integration onto current main.
During integration onto `86c8168`, the existing resource-backed phaser and
rotary paths remain first-class consumers. Static phaser admission applies to
the fallback path; resource-backed phaser processing is not replaced. Main's
modulation receiver scales and ordering are preserved. The deleted historical
matrix-depth suite is replaced by a focused assignable-LFO endpoint suite using
the current Engine fixture, including zero-writer, partition and allocation
checks. The candidate archive remains unapplied research source.

The resolved main integration passed 23 optimized C++17 suites using main's
unchanged DSP Lab `7fdcc3e4ae6e773a8223a68c13a86b2e2f5671ad` header pin,
verified against the installed dependency hashes. Besides the ported fixes,
these checks cover the existing resource-backed phaser core/tables/control
words/runtime, rotary/Classic chorus, Wave Shaper, imported state, legacy
upgrades, oscillator section modulation and per-lane Unison LFO phase. Build
scratch was removed. This is native functional regression coverage, not a new
full-bank sonic score or hardware installation test.

The user stopped the investigator campaign and requested local unsigned commits.
This checkpoint builds on `d9c96be309d9a58b734d651cb3dacbe2ee7d5ec8` on the
research branch. It is not a release, a public-main merge or a device install.

## Maintained source corrections

- Imported Classic waveform-1 chorus consumes authored delay and feedback even
  without a modulation assignment. The existing recovered consumer takes
  precedence. This changes dispatch, not its wet arithmetic.
- Imported static phaser reaches the existing processor without requiring a
  modulation assignment. Remembering the configured owner prevents an imported
  to native mask/profile rebind from incorrectly erasing an assigned tail.
- Static assignable LFO1 maximum depth uses the measured Q23 endpoint. Preserve
  the separately qualified Noise endpoint and addressed-depth behavior.
- Ordinary imported fallback distortion selectors 6 and 18 consume the TI
  interior wet/dry law. Imported carriers and already-correct Legacy consumers
  remain unchanged; a blanket importer rescale would double-scale those paths.

Sources are replacement investigators 003, 006 **v2**, and 010. Do not apply the
superseded 006 v1 patch: its owner-rebind tail bug was reproduced and corrected.

## Qualification and remaining adverse results

The current-source full-patch baseline used frozen d9c/v8/keyfollow1 resources,
directly parsed local EDM and seeded random directory originals, raw stereo
48 kHz/block 256, and unfitted comparisons. The complete primary selection has
249 unique EDM programs (256 bank entries) and 256 random programs. One random
reference is silent and remains unscored; another preset is audible on TI2 but
silent in baseline Virion. Input/Vocoder categories are excluded. The independent
128-program holdout was not used. These baseline measurements are **not**
measurements of this newly combined source.

Chorus qualification: 24 authored presets, 16 changed and eight exact controls;
all 96 regional rows, including 61 with an adverse field, were retained. No
full-render clipping increase was observed. Phaser joint qualification used 32
presets: four additional static-phaser positives changed and 28 remained exact.
All 64 final phaser/joint v2 WAVs matched their v1 case outputs; lifecycle guards
separately verify the v2 ownership fix. LFO1/fallback-mix qualification used 16
four-arm cases: three joint changes, 13 exact controls, no new clipping, with all
26 adverse pair-regions retained.

Enabling previously omitted processing exposes remaining fidelity gaps. Padza's
existing approximate phaser wet model worsens spectral error; its TI2/native
off-response differs. ELEFO retains an attack-region regression dependent on the
maximum cutoff modulation. Supported consumer/unit corrections are preserved;
these results are not claims of uniform sonic improvement or listening parity.
No limiter, compensating gain or preset exception was added.

The final combined source passed 14 optimized C++17 suites: chorus dispatch,
static phaser admission, fallback mix, matrix depth, phaser feedback core and
Engine, effects, effect bypass, static EQ, Classic delay, routed delay, Engine,
preset persistence and patch updates. This includes 768 chorus profile cases,
2,520 fallback-mix streams, rates, reset/tails, masks and allocation guards.
Only Makefile target placement required integration resolution. Temporary build
outputs were removed after verification. Hardware/ARM/wrapper qualification and
new full-bank sonic scoring of the combined source were not performed.

## Experimental work

Further unison, original-word phaser, delay and Patch Volume proposals are kept
as explicit source patches with their dependencies and limitations. They are not
enabled by this checkpoint. Unison level/spectral improvements coexist with worse
waveform residuals and clipping. Delay modulation requires an admission/startup
contract. Patch Volume needs further ownership, active-effect routing and wrapper
qualification. A missing static reverb-type consumer was proved, but no reverb
geometry correction was qualified.

Private firmware, captured state vectors, extracted tables, source presets,
reference audio and bulk traces are excluded from these commits. Detailed local
scalar/hash/recipe evidence remains in the stopped campaign's ignored private
directory. The reusable capture tooling is separately committed in DSP Lab at
`aae090cac2bfc1d872089e052720e5e676a06263` and
`61e80314bce986a19a0383a3faf4b20e0e51e585`; this checkpoint does not upgrade the
consumer dependency pin.
