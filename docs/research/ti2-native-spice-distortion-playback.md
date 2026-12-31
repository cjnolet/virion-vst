# Native spice distortion playback

Mint, Curry, Saffron, Onion, Pepper and Chili (selectors20–25) now run the
recovered56C09 graph through `distortion_spice_word::Stream` and `Runtime`
in ordinary and expanded Effects, for authored and imported patches. Their
legacy filters/nonlinearities and duplicate portable tanh/bias branch are
deleted. Distortion1–11 and wider engine substitutions remain open; this is
not a fallback-free engine.

The stream preserves the six original filter/nonlinearity topologies,
independently rounded wide59587 filter addition, dry/wet ramps, high-cut
cooldown and retained histories. It processes one stereo sample without
buffering, added latency, processing allocation or a fitted bus gain. It uses
the existing normalized signed24 Engine/Character boundary. The chain is
Filter Bank → Distortion → EQ → output high-pass → Patch Volume.

Drive, Mix, Tone and High Cut carriers invert to original byte coordinates.
Tone is the unexpanded unipolar coordinate (`64 + 64 * distortionTone`);
only Mix expands its positive endpoint. Matrix95/127 offsets apply in the
original coordinate domain. Controls are fixed for each64-frame vector.
Mix0 still visits the original graph. Software bypass clears its owner.

## Resources and lifecycle

Extract the private static tables and standard modern MAIN globals locally:

```sh
python research/extract_distortion_spice_resource.py /private/path/TI.bin \
  --output /private/path/new-spice-resource
```

Both wrappers load `ti2-distortion-spice.bin` from Content. The render CLI and
MPC builder accept `--ti2-distortion-spice FILE`. A48kHz Engine is required
behind host-rate conversion. Missing resources, unsupported Engine rates and
incompatible research profiles reject selection. They do not select another
transfer. Voice banks receive the same setup-time immutable resource binding.

All612 loader words at Y555FF..Y55862 are populated. The bundle contains no
invented holes or mutable Wave Shaper data. The extractor authenticates
MAIN56533's descriptor5B8A5 and executable copy body5B8AB; that body copies
56521 to X1FA8. Entering the descriptor as code is not valid reference evidence.

A selector change constructs fresh histories at the next vector boundary.
Leaving the family, bypass, panic and reset clear the owner; copies retain
an in-progress stream. Cross-family changes start the new adapter's local
clock. These are explicit adapter policies, not qualification of original
program-pool reuse, supervisor scheduling or graph fades.

## Verification

The [scalar receipt](../validation/ti2-native-spice-distortion-playback.json)
separates original-instruction qualification, synthetic contracts, actual
private-resource tests, full native regression and MPC wrapper/SDK scopes.
The strict references use matching FORCE_INTERPRETER/DEBUGGER=0 archives,
genuine MMU mapping, zero faults, empty stderr and no DEBUG-mode notices.
No gain, delay or phase fitting is used.

The separate modern MAIN cohort runs1024 vectors per selector,6144 total,
with786432 inner output words,786432 outer output words and276480 retained
stream-state words exact in optimized and UBSan builds. The existing broad
and live-epoch RNG recipe remains separately selectable; this static cohort
does not qualify arbitrary mutable epochs or dense fractional controls.

Native stream checks cover3072 vectors and393216 exact output words plus all
histories, copy/reset/retry, invalid inputs and allocation checks. Runtime
checks cover all128 byte carriers, matrix endpoints,1536 vectors, mid-vector
controls/selector edits, both Effects topologies, Engine guards/voice banks
and actual Desktop Content. ASan/UBSan checks include actual resources and
regressions for native selectors12–19. Synthetic fixtures prove plumbing,
not TI2 fidelity; old fitted Mint assertions were replaced by exact vector
graph composition, while Cabinet audibility assertions remain unchanged.

The actual MPC class wrapper tests all six selectors with note60/velocity100,
128-frame blocks, state restoration, no processing allocations and44.1/48/96kHz
hosts with a48kHz Engine. A missing-resource control at48kHz requires the
formatted PATCH RESOURCE ERROR and no substitute audio.

The full `make -j4 all test` gate passes with243 compiler invocations. A fresh
actual native SDK build using standard compact-profile preparation passes all19
`host_sim` checks with no warnings or failures: default-factory MIDI audibility,
32/128/512-frame blocks, all2084 parameters restored and a byte-identical
re-saved chunk. This ABI/state smoke is separate from the six-mode audio
cohort. All completed owned test/build workspaces were removed.

Full-preset sonic/listening acceptance, original complete owner/event lifetime,
ARM builds, physical MPC and hardware CPU qualification remain separate work.
Firmware, extracted tables, snapshots and audio remain private.
