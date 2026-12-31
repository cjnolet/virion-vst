# Native TI2 Character playback

The current native raw-control path uses the unified guarded Character bus
specified in [the integration contract](ti2-character-integration.md).
The earlier component adapter below remains available for explicit portable
state. Its missing-resource dry behavior and software-enable reset rules do
not apply to native raw controls. Native controls reject unavailable resources,
ignore the retained Virion bypass, and latch selector changes at64-frame
boundaries. Both private formats are recognized; native Vintage3 requires the
complete 22,773-byte bundle with the authenticated empty graph. The earlier
21,634-byte bundle remains usable for its fixed/Widener/Cabinet profiles.

The validation receipts below describe the original component and editor
integration cohorts; [the new merge record](../validation/ti2-native-character-main-merge.json)
qualifies the combined native and compatibility paths.

Normal playback consumes the recovered signed24 processors for Vintage1/2,
Pad Opener, Lead Enhancer, Bass Enhancer, Stereo Widener and Speaker Cabinet.
Vintage3 preserves the OS5.1.7 empty template: it does not color the signal.
The shared implementation is in `include/virion/ti2_character_effect.hpp` and
is used by both desktop and MPC. Production never executes firmware.

The fixed profiles use independently generated 44.1/48kHz coefficient banks.
They do not consume Amount or Tune. Widener uses the limited stereo sum,
four original bandpasses and signed wet additions. Cabinet uses two parallel
stereo bandpasses and the original shifted gain node. Amount0 does not bypass
Cabinet or clear its tails. There is one Cabinet model: no cabinet-type,
microphone, convolution/IR or additional cabinet control exists in this graph.

The skin already binds the Character Type selector to all nine modes. Select
Speaker Cabinet or Stereo Widener to reveal Amount/Tune. Fixed modes and
Vintage3 hide those inactive controls. Existing stable parameter indices,
host aliases, saved fields and preset mappings remain unchanged. Main uses the original raw0..127 Amount/Tune controls. Raw bytes are
authoritative when present. Legacy normalized/Hz state remains readable;
normalized1 maps to `127*65536`, not `8388607`, and the legacy logarithmic
Tune carrier is decoded before processing.

Audio enters/exits the recovered processors at normalized signed24 level,
with bounded ingress and nearest rounding matching the existing engine bus.
Character consumes the completed per-part effects output before POSTMIX,
including the reverb return. The adapter preserves original64 vector edges across host partitions. Live
control edits take effect at the next vector and retain histories. Explicit
reset, rate, enable and selector changes construct clean native histories;
ordinary unchanged host settings refreshes preserve them. No render allocation,
additional buffering latency, dry blend or fitted compensation is added.

Private resources are required. `EffectResources::load` validates the exact
bundle size/header, both fixed banks and agreement of their original rate
words with Widener/Cabinet tables. Resources are immutable and loaded outside
rendering. Invalid resource replacement leaves the current setup intact.
`Engine::setTI2CharacterResource` rejects replacement while voices sound.
`Engine::ti2CharacterStatus` exposes ready/missing-resource/unsupported-rate
and failure states. Missing resources and unsupported rates leave the input
unchanged; they never select an approximate Character substitute. Internal
processing failure produces silence until reconstruction/reset.

Both wrappers load `Content/ti2-character.bin`. The desktop CMake content list
includes it, and `scripts/build_mpc.py --ti2-character /private/ti2-character.bin`
stages it for MPC packaging. `scripts/render_sequence.cpp` accepts the same
`--ti2-character` argument. Keep the bundle, firmware and contextual data
private and ignored; no firmware-derived coefficient tables belong in Git.

Build a fresh resource with the provenance-verified original interpreter:

```sh
python research/extract_character_effect.py \
  --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/reference-interpreter \
  --context-44100 /private/live-rate-context/context-44100.json \
  --context-48000 /private/live-rate-context/context-48000.json \
  --output /private/ti2-character.bin
```

The builder authenticates the firmware, archive hashes and two original DSP
rate contexts, executes the original fixed-profile coefficient helpers and
authenticates the Widener/Cabinet graph/resources. Its receipt records hashes
without publishing the resource. MMU fallback is rejected. DSP Lab removes
the disposable interpreter runner, seeds and plans.

Reproduce the production/skin checks with the pinned DSP Lab interpreter:

```sh
python research/check_character_effect.py \
  --resource /private/ti2-character.bin --sdk /path/to/mpc-plugin-builder-sdk \
  --envelopes /private/ti2-envelope.tables \
  --skin-python /path/to/python-with-Pillow --output /private/character-o2.json
```

Repeat with `--ubsan` and a fresh receipt. This checks exact bridge output
against independently advanced recovered graphs at both rates, nonaligned
partitions, ordinary host refreshes, automation, tails, reset, zero allocations,
Engine audibility, malformed bundles, desktop Content loading and actual MPC
host alias writes for every requested selector. Skin visibility tests inspect
the existing generated artifacts without regenerating them.

This integration does not reproduce the complete firmware owner pool,
background allocation/crossfade scheduler or every received-program transition.
It does not establish complete preset parity, physical MPC behavior, ARM
performance or validation in every DAW. Existing expanded/research processors
retain their separately authored behavior. The original instruction comparison
scripts for fixed Character, Widener and Cabinet remain the component fidelity
entrypoints; native integration tests are a separate claim.

The broad legacy skin tests `test_fx_has_two_stages_with_every_effect_control_reachable`
and `test_fx_type_headers_and_adaptive_native_visibility` also fail on the
unchanged741a9bc base (hidden raw metadata and an aggregate handle/predicate
mismatch). Their baseline receipt is retained separately. The focused native
Character test checks actual generated physical aliases and visibility across
all9 Character selectors and all26 Distortion selectors; it does not treat
those unrelated broad tests as passing.

The [final scalar summary](../validation/ti2-character-effects-summary.json)
indexes73 passing build/execution checks across optimized, UBSan, original
instruction and focused skin cohorts. Original fixed-profile playback banks
pass at both rates; Widener/Cabinet instruction comparisons report zero word
error. Temporary workspaces and owned Python caches were removed. The private
21,634-byte playback bundle and its local Content copy are retained deliberately
for builds; firmware and shared reference inputs were left in their original
locations. Changes are isolated on `codex/ti2-character-effects`.

Main integration preserves the current native Analog Boost/EQ paths, the
Settings count of enabled effects, and the current DSP Lab pin `22502a639b0f92634b7be846572f1e33f7096d29`. The separate voice-runtime
commits on the development base are excluded. Main's MPC velocity processing
requires a velocity-guard envelope resource (v3 or newer); the integration
fixture is authenticated v4 data recovered with the existing envelope extractor.
The earlier v2-fixture failures are retained privately, without weakening that
resource requirement. Main integration receipts use the `ti2-character-main-`
prefix; earlier receipts retain their original source/dependency provenance.

The [main integration summary](../validation/ti2-character-main-summary.json)
indexes the passing combined checks. An unrelated general phaserStages range
test failure was reproduced on unchanged main and is retained in its baseline
receipt; Character selector ranges, native controls and visibility pass.

The [editor integration summary](../validation/ti2-character-main-editor-summary.json)
records the final complete optimized gate after the concurrent0.1.44 editor
update. All17 build/execution phases pass on the combined tree.
