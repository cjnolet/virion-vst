# Non-input TI2 capability completion

Current firmware recovery continues in the
[TI2 exact-behavior campaign](ti2-completion-100/README.md). The implementation
and validation counts below describe earlier checkpoints; they do not certify
the newer work or close its remaining integration boundaries.

The requested scope is every TI2 Single-mode capability except functions that require external audio input. Multi mode and part routing are explicitly out of scope: the user will use separate Virion instances. **This branch is not complete TI2 Single-mode support or a qualified release.**

The implementation is isolated on `codex/ti2-capability-completion`, starting from `c414703034c62670bac2172f59c6cafd411a79b1`. It integrates the recovered-control candidate from the separate preset-audit worktree without changing that worktree, then extends legacy upgrading and regression coverage. The existing `main` worktree and installed plugins are untouched.

The subsequent [main integration](ti2-capability-main-integration.md) preserves
the newer browser, transient-plot, LFO3-rate and Room Send/Split fixes. Counts
and parameter indices below describe their frozen checkpoints; the integration
receipt records the current schema and combined-source validation.

## Implemented in this checkpoint

* **Velocity to OSC1 and OSC2 Shape, A175/A176:** retain both raw depths, consume expanded note velocity, and apply the recovered accumulator mapping to the corresponding oscillator's shape coordinate. Depth64 is neutral. Opposing modulation combines before saturation.
* **Velocity to Panorama, A189:** retain the raw depth and apply its recovered two-MAC mapping before the panorama transfer. Opposite depths mirror the stereo response.
* **Matrix destination 88, Osc Initial Phase:** expose the recovered name and native consumer; latch the phase carrier per note, preserve held notes during route edits, and carry the phase into oscillator/resource paths. This closes the unsupported destination in the acquired corpus. It does not certify every oscillator/allocation combination against firmware.
* **Imported F1 cutoff:** retain carriers through 20,480 Hz in appended metadata, while preserving the original public control's 18 kHz range and normalized automation semantics. Explicit live edits replace the retained carrier; host/project state restores it.
* **Legacy program versions 9/10/11:** use the recovered OS 5.1.7 upgrade sequence to produce one effective v12 playback view, including threshold-dependent defaults, Chorus replacement, Ring Mod, Arp, six relocated bytes and additional envelopes. Original SysEx and addressing remain unchanged for lossless export. The view is idempotent; unknown versions and non-512 encodings are not extrapolated.
* **Input-preset classification:** use that same playback view when deciding whether an input-dependent patch belongs in the catalogue. Legacy Input Mode at byte 101 is authoritative for v9/v10; stale modern storage must neither admit an active input patch nor exclude a normal synth patch. This correctly excludes three additional acquired User occurrences without changing the 256 EDM entries.
* **Validation integration:** include the new native regressions in `make test` and the retained-cutoff/velocity adapter case in the MPC build wrapper. The full-corpus audit now compares canonical playback controls while importing the original wire message.

The recovered Phaser control/coefficient helper is retained as research code. It is **not** a completed Phaser processor. Vintage 3's copy-only evidence is retained with its documented release-tail qualification limits.

## Compatibility and verification

The original 5,826 internal parameter slots retain their IDs/indices and established automatable ranges; four metadata fields append, for 5,830 total parameters and 519 serializable native fields. Derived read-only matrix menus now include destination 88. Older sparse/native states default the new velocity depths to 64 and the optional cutoff carrier to 0. Equality, native serialization and MPC snapshot paths include the new state.

The full native `make -j4 test` passes with the consumer's pinned DSP Lab C++ headers. Additional focused tests pass for audible positive/negative Shape Velocity on both sources, stereo Panorama response, independent phase latches on overlapping notes, callback partition invariance, 128 legacy-upgrade boundary cases, source/export identity and the full MPC adapter plus its explicit preset-feature state case. The 128 cases are native regression oracles, not 128 new firmware captures.

Current build/corpus outcomes and source/input hashes are retained locally under `private/capability-completion/`. A native build or successful state audit does not establish sonic parity, ARM/device performance or complete effect coverage. The strict corpus coverage gate is expected to remain incomplete until the remaining modules are implemented and qualified. Initial archive-path, missing-Pillow and audit-variable setup failures are retained separately from successful measurements.

### Final source validation

The final audit reads all 3,584 acquired occurrences. It admits 2,899 patches
(256 EDM and 2,643 User) and excludes 685 User occurrences under the canonical
Empty/Input/Vocoder policy. Checked mapping, snapshot, serialization, finite
output, supported-route and material-cutoff-clamp checks pass. The strict
feature-coverage command still exits 2: selected but unobserved Character,
Phaser and Filter Bank work remains, and the three zero-ingress Chorus cases
retain their upstream dependency diagnosis. Analog Boost was absent from this
resource cohort, so its missing wet counter is not evidence that its existing
resource-backed implementation is absent.

The final source builds with an isolated installation of the exact DSP Lab
pin. The native SDK host passes 19 checks, including a byte-identical state
round trip, finite output, silence retirement and no main-pass clipping. Its
510 warnings concern retained hidden/reserved parameter slots with empty
names. The final loader regression, 31 skin tests, 9 static-panel tests and 5
parameter-catalogue tests pass. The three focused native tests also pass UBSan.
The reviewed header/schema/probe hashes match the final audit receipt,
including the catalogue header and original-wire diagnostic bytes.

[The maintained scalar summary](../validation/ti2-single-mode-capability-checkpoint.json)
records these results and the incomplete coverage status. Final per-preset
records and a readable CSV remain local under `private/capability-completion/`.
Superseded per-preset output was reduced to its receipt, hash and three-entry
policy delta; disposable binaries, WAVs, installed test dependencies, resource
copies and Python caches were removed. Changes are staged on the isolated
branch; creating a signed commit was blocked by interactive GPG pinentry.

## Independent Unison LFO phase follow-up

The next implementation adds `tiModulation.unisonLfoPhase`, with a frozen native
preset default of 64 and a raw range of 0–127. Canonical TI byte 507 and upgraded
legacy byte 100 now reach this consumer. The UI displays −64 to +63, with zero
neutral. Soft Knob destination 21 and matrix destination 61 are connected.
Existing parameter identities and automation ranges remain fixed; the field
appends at parameter 5830, followed by four dropdown UI parameters. The resulting
schema has 520 serializable native fields, 5,835 internal parameters and 202
editable parameters.

Each linked lane has preallocated LFO, modulation and envelope histories while
its oscillator/filter/noise histories retain their physical lane. Adjacent phase
copies apply `(raw - 64) * 131072` modulo 24 bits; raw127 is unexpanded. Mono LFO
clocks retain lane histories between notes; poly, triggered, key-followed and
one-shot LFOs run per lane. Live phase edits preserve parent clocks and held
envelopes. Native flat-matrix LFO routes also consume the control. Independent
filter modulation disables shared Unison filtering. A singleton or inactive
LFO modulation retains the old path. These are implementation contracts, not
proof that every firmware update, waveform or lane-allocation edge is identical.

The OSC Unison panel adds LFO PHASE on Q-Link 6. Its five controls fit within the
existing card; OSC3 retains Q-Link 15. A generated preview was inspected at
1280 × 800 with the plugin content constrained to 1280 × 628. Native skin,
static-panel and catalogue checks pass, as do the full O2 adapter suite and the
focused preset/Soft Knob/state test. Further final-source validation is recorded
under `private/unison-lfo-completion/`.

The first source-isolation test was invalid because hard-pan smoothing had not
settled; setting the fixture before prepare fixes that precondition. A later
matrix assertion incorrectly treated Constant10% as a unit source: amount32
produces a .025-cycle adjacent offset, not .25. Both failures are retained;
neither is hidden by loosening a numerical threshold.

Final native and UBSan checks pass, including explicit one-shot, trigger,
key-follow, fade, contour and tempo-sync modes and sample-scheduled held
phase/rate/tempo/release edits. The unaffected native cohort remains exactly
15,360,480 bytes identical to `c414703` at the declared rates, block sizes and
profiles. This cohort does not test TI2 sonic equivalence.

A fresh audit reads all 3,584 acquired occurrences, admitting the same 2,899.
Checked mapping, snapshot, serialization, finite-output and supported-route
checks pass. Nonzero unmapped legacy byte100 occurrences drop from 127 to five
in EDM and 2,543 to zero in User; all five retained EDM byte100 cases are v12
layout, where byte100 is not the legacy phase control. Canonical byte507 drops
from 99 to zero unmapped EDM occurrences. The strict activation gate still
exits 2 for the documented Character/Phaser/Filter Bank gaps and upstream-null
Chorus cases.

The final native SDK build passes. With the actual acquired resource cohort,
the synchronous offline host passes 19 checks for both the full 5,835-parameter
schema and a freshly generated 2,068-slot grouped MPC profile. Both produce
sound, restore byte-identical chunks and retire to silence. The grouped profile
has no warnings; the full legacy surface has 505 hidden/reserved-name warnings.
The SDK host renders faster than real time: running its same seed without the
existing `VIRION_SYNC_HOST_TEST=1` mode produces a Resource Status mismatch
after restore and a silent 512-frame block-size pass. Both failed and successful
receipts are retained. The controlled mode intervention identifies scheduling
dependence; it does not resolve or qualify the unpaced asynchronous path.

The real Engine Thread suite also passes with actual resources, including the
new exact direct/worker PCM case at 48 and 44.1 kHz, callback splits, held
control/transport changes, preset restore and declared latency. The new case
runs in the ordinary worker suite as well as its `--unison-lfo` entrypoint.
The suite also passes without optional source resources, retaining the mandatory
factory MIDI banks. An earlier empty fixture failed before executing tests; its
setup failure is retained separately. The existing synchronous-unpaced-host
regression passes. These actual-worker results are distinct from the SDK host's
synchronous offline mode; none establishes MPC hardware performance.

[The linked-phase scalar summary](../validation/ti2-unison-lfo-phase-checkpoint.json)
records the final source hashes, separate validation cohorts and remaining gaps.

Initial build/host setup failures are retained: Zig's default cache was outside
the writable sandbox; an acquired host profile described the older ABI; a
first grouped fixture omitted Q-Links.json. The successful build uses owned
temporary caches, and the grouped fixture regenerates the current profile from
TUI.json, Q-Links.json and parameters.json. The original archive is untouched.

Full TI2 waveform/timing equivalence, original multi-lane lifecycle captures and
MPC hardware cost remain unqualified. This addition does not close Phaser,
Control Smooth Mode, Character or Filter Bank requirements.

## Remaining required work

The original-word campaign has since integrated exact components for all 25
distortion selectors, Character 0–8, Filter Bank 1–8, Classic Delay, Classic
Reverb and Raw511 late delay. Control Smooth and Channel Volume also have
recovered owners. These results supersede earlier statements that no such
component exists. They do not establish that normal imported playback uses
them. See the [current campaign ledger](ti2-completion-100/README.md) and
[combined gates through073](../validation/ti2-completion-100-effects-through073-integration.json).

Remaining original-word implementation includes advanced oscillator families,
quality-dependent oscillator paths, Chorus families, Tape Delay, Filter Bank
VariSlope 9–11, complete Phaser composition, canonical allocator/cache/DMA
integration, remaining control/destination ownership, and complete normal
playback/host integration. Original multi-lane Unison lifecycle, arpeggiator,
complete preset behavior and final host/device qualification also remain open.
Missing runtime contexts are explicit failures; they are never filled with
invented resource words, substitute signals or guessed update clocks.

The table below retains the earlier normal-playback requirements. Component
recoveries are tracked in the current campaign rather than inferred from the
historical counts or preset activation counters.

These are outstanding requirements, not additional exceptions to the requested scope:

| Capability | Remaining implementation/evidence |
|---|---|
| Unison LFO Phase qualification | Independent lane modulation, waveform/history, native/TI routes, mono/poly/trigger/envelope and live phase/lane edits are implemented. Complete original multi-lane timing/lifecycle and MPC CPU qualification remain required. |
| Control Smooth Mode | Recover and implement Off/On/Auto/Note and musical-clock quantization semantics, including startup, queue consumption and affected control laws. Prior live-edit observations do not identify these laws. |
| Phaser | The [Phaser integration](ti2-phaser-integration.md) connects the recovered processor, controls, private resource and shared stereo bus. Original lifecycle/fractional automation equivalence, full-chain fidelity and MPC qualification remain open. |
| Character | Implement and qualify the nonneutral profiles and Widener on the normal imported path, respecting the copy-only Vintage 3 evidence and Cabinet's distinct topology. Analog Boost already has a resource-backed 48 kHz path; missing resources are not a new algorithm implementation. |
| Filter Bank | Complete normal static admission and actual model/control laws for the remaining selectors, then investigate resulting level/clipping/CPU cascades. |
| Remaining effect variants | Qualify type-specific Delay/Reverb/Chorus and other feedback, modulation and state behavior; execution counters alone do not prove original algorithms. |
| Other named unmapped controls | Resolve Channel Volume, Balance and remaining Single-mode/layout-specific semantics before adding consumers. Metadata/undefined addresses are not presumed audio controls. Multi-only controls are out of scope. |
| Single-mode controller/global behavior | Provide the remaining meaningful controller/global and host equivalents for a Single patch, distinguishing hardware configuration from synthesis behavior. Multi mode and part routing are not requirements. |
| Complete inventory | Review all 654 named descriptions, aliases and mode-dependent controls, with actual engine and skin evidence. The inventory's unverified status is not a count of 654 absent functions. |

External-input routing, vocoder, follower, external FM/ring inputs and Atomizer's external-input workflow remain excluded by the user's stated exception. No input-dependent requirement is replaced by an approximation driven from the synth bus.

No branch was pushed, plugin installed, device contacted or host restarted. Disposable test binaries, audio, package copies and caches are removed by DSP Lab workspaces after their jobs finish; maintained source and scalar/log evidence remain.
