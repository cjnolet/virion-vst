# TI2 control-semantics follow-up

This continues the frozen [preset activation audit](preset-feature-activation.md).
It is an in-progress implementation and original-firmware investigation, not a
release qualification or a claim that every TI2 control now works. The original
baseline report and failed hypotheses remain unchanged.

The combined candidate starts at `c3bfd472acb982660b8b9d1e86a2abd56824d7be`.
Original audio renders use the user's local TI2 firmware through the calibrated OsTIrus 2.2.30
adapter, with exact 512-byte program readbacks, two DSP MMU mappings, no emulator
faults and finite output. Audio comparisons retain the original level, timing,
polarity, clipping and complete buffers. No device was contacted. Firmware,
snapshots, tables and audio are not distributed.

## Recovered controls and implementation status

| Control | Recovered behavior | Candidate and remaining qualification |
| --- | --- | --- |
| Shape velocity, A175/A176 | Expanded bipolar setter, expanded MIDI velocity and one accumulator MAC. | Imported and applied to each source's shape coordinate. Sparse/old state, equality, host metadata and native response checks pass. |
| Panorama velocity, A189 | Same setter/velocity expansion, but two MACs. | Imported and applied before the panorama transfer. The original stereo ratio and inverse-depth mirror controls pass. |
| F1 cutoff, A40 | Imported upper carrier reaches 20,480 Hz. The existing public control's 18 kHz maximum must not erase it on load. | Retained in appended metadata; explicit live cutoff edits supersede it. Existing automation range and IDs stay fixed. Focused actual SDK state path passes; full SDK/ARM release qualification is pending. |
| Matrix destination 88 | Osc Initial Phase, sharing A163's receiver. Live edits leave a held note unchanged and affect the next note. The 13 affected acquired presets retain destination 88 after original v9 upgrade. | Note-on latch candidate and bounded native tests pass. Multi-note/free allocation, resource-backed wavetable/grain and coupled Classic coverage remain open. |
| Phaser Mix, A213 | Piecewise equal-power coefficient with expanded endpoint and quarter-scale dry storage. | Exact stored-word helper; not yet a replacement audio processor. |
| Phaser Frequency, A216 | Raw control coordinate, **not** the ordinary filter cutoff-Hz setter. | Exact stored-word helper and coefficient generator. Importer/audio integration remains open. |
| Phaser Depth, A215 | Unexpanded depth scales the remaining frequency-coordinate distance. | Every raw frequency/depth pair matches original stored words. |
| Phaser Feedback/Spread, A217/A218 | Feedback uses the ordinary bipolar endpoint. Spread controls a separate coefficient-table dimension; it is not simply stereo LFO phase. | Exact stored-word helpers and original coefficient checks. |
| Phaser Stages, A212 | Bounded selector chooses one through six second-order sections. | Existing native first-order sections require replacement/qualification before broad admission. Rate uses the already identified common effect-rate handler. |
| Filter Bank Mix, A276 | Types 5 through 11 process as inserts and ignore stored Mix in the declared original contrasts. | Audit expectation corrected for all seven selectors. Existing native models/admission are not automatically promoted by this finding. |
| Character types 1 through 6 | Original contrasts show fixed profiles rather than a universal Amount wet/dry blend. | Existing approximations are not generally qualified. Type 3 has the separate result below. |
| Character type 3, Vintage 3 | Selector reaches a copy-only template. Six waveform/level pairs have identical sustained output to dry, but three complete-buffer pairs differ slightly. Repeats locate the reproduced difference after note-off. | Narrow imported-TI candidate prevents native nonlinear coloration. Native-authored transfer is preserved. Tail nuance remains unresolved; this is not a claim of exact whole-effect equivalence. |
| Unison LFO Phase, canonical 507 / legacy 100 | Ordinary linked-copy offset is `(raw - 64) * 131072`, added modulo 24 bits to the source phase. Raw 127 is unexpanded. Fraction/history and adjacent state remain unchanged. | Independent native lane modulation is now implemented; see the [follow-up checkpoint](ti2-capability-completion.md#independent-unison-lfo-phase-follow-up). Original component/audio evidence below remains the same limited cohort; it does not establish complete multi-lane timing or waveform fidelity. |
| Control Smooth Mode, A153 | TI2 names Off, On, Auto, Note and 17 musical quantization selections. Firmware queues parameter changes; the quantized path consumes the musical clock/countdown state. | Seven live-cutoff conditions inspected. Exact smoothing/Note laws and quantized startup/clock behavior remain open; do not replace them with one guessed smoothing time. |

## Differential and audio evidence

The Shape/Panorama checker matches 131,072 original accumulator cases.
The Phaser checker matches 33,280 stored control words and 163,840 coefficient
pairs, each checked in both coefficient memories. The latter uses 32,768
deterministic cutoff/spread conditions, including fractional interpolation.
It consumes independently extracted private tables. The Phaser table begins
64 words before the classic filter feedback table; substituting the latter's
first row would be wrong.

The ordinary linked-LFO checker matches 8,192 original phase copies, including
wraparound and the signed endpoints. Sixteen original audio contrasts establish
the positive/null controls: changing Unison LFO Phase is an exact null with one
lane, and with two lanes when LFO pitch depth is neutral. It changes the two-lane
output with active pitch modulation. These tests do not establish all LFO
waveforms, rates, trigger/sync modes or the complete lane-link topology.

Twelve additional Character captures compare three source shapes and two patch
volumes against dry. Only three of the six complete-buffer comparisons are
byte-identical. Eight follow-up renders repeat the two differing shape cases:
each condition repeats byte for byte; before-note, attack, steady and
pre-release regions are exact to dry; the difference is confined to release.
Release residual RMS is approximately -125.41 dBFS for shape 64 and -115.87 dBFS
for shape 127 at patch volume 80. The candidate removes the unsupported native
nonlinear coloration but does not reproduce that tiny release difference.
Eight additional 44.1 kHz repeat captures give exact pre-release regions again:
shape 64 is fully exact to dry, while shape 127 retains a release-only residual
of approximately -120.97 dBFS. Same-condition repeats remain exact.
The new native regression fails before the candidate and passes afterward,
including native-authored and adjacent-selector positive controls.

The earlier 20-render Phaser Mix hypothesis remains **failed**: all 16 middle
Mix conditions exceeded the predeclared `1e-6` absolute residual threshold when
predicted by adding the captured endpoint audio. Exact control/coefficient
arithmetic does not make that whole-audio superposition test pass. Fixed-point
audio processing, feedback, updates and state still require their own checks.

## Control Smooth Mode diagnostic

The first strict live-cutoff series completed modes 0 through 4, then stopped
at mode 8 because the original renderer rejected silence. Mode 20 was not run
in that strict series. That failure and incomplete status are retained.

A separate, explicitly declared seven-condition observation reran the fixed
set with initial **and final** full readbacks and a 2,048-frame edit-transition
region. Modes 8 and 20 remained silent despite exact stored control readbacks,
two MMU mappings and no emulator faults. Their renderer exit 1 remains recorded;
they are labeled `silent_control_observation` and excluded from reference
comparison admission. They are not favorable retries or sonic matches.

Modes 1 through 4 differ from Off before the live edit, but the tested edit
transition, subsequent held region and next-note region match Off. This does not
establish a Note-mode latch, a universal smoothing slope or a zero-cost bypass.
The original queue and musical-clock/countdown paths are identified; whether
the silent startup depended on this fixture's setup history was then tested
separately.

The four-case startup intervention first repeats the two silent controls, then
loads and applies the same setup with smoothing Off and activates the requested
mode at frame 47,104, before the initial readback and note. Both primed cases
restore sound while all 512 initial and final target values match. The earlier
attempt to activate at frame 45,056 failed its scheduling precondition, before
running a primed capture: bulk setters actually extend through frame 46,080.
That setup failure and its one completed silent control are retained separately.
The successful intervention changes setup history, not the target program's
mode; it is not permission to disable quantization in imported presets.

Seven further primed conditions use MIDI CC40 for Cutoff, and seven use MIDI
CC10 for Panorama, through an explicitly distinct reference-adapter event.
Every case passes both full readbacks, MMU/fault/finite/non-silence gates.
The tested before-edit, short transition, held and next-note regions match Off
for both targets across the selected modes. A general smoothing law is still
not identified by these captures; no Control Smooth runtime implementation is
promoted. The acquired corpus has no quantized EDM occurrence and six quantized
User occurrences (modes 5, 6 and 7); the endpoint probe modes are not evidence
that those six programs are invalid.

## Corpus follow-up

The follow-up probe independently checks the new raw velocity controls and F1
carrier, and hashes the complete native header closure plus schema/generator
inputs. It loads all 2,902 eligible occurrences from the same acquired snapshot
(256 EDM and 2,646 User), retaining the 682 existing exclusions. No fresh device
inventory or acquired native `.virion` corpus is implied.

Mapping, snapshot, serialization and finite-output checks pass. No material F1
carrier clamp or unsupported matrix destination remains in the acquired cohort.
Remaining Engine-value differences include floating-point parameter projection;
they are retained, not declared sonic errors solely from a field comparison.

| Selected processing with no observed wet work | EDM | User |
| --- | ---: | ---: |
| Character, excluding the recovered type-3 copy-only selector | 215 | 1,939 |
| Phaser | 56 | 588 |
| Filter Bank | 6 | 0 |
| Chorus | 0 | 3 |

The three Chorus cases retain their original causal result: bypassing upstream
Distortion alone produces nonzero Chorus ingress/work; restoring it returns both
to zero. They are not evidence of a Chorus admission failure. Wet-work counts
identify executed processing, not TI2 sonic fidelity.

The strict audit intentionally exits 2 because runtime coverage is incomplete;
the compiled probe exits 0. Analog Boost resource/input-level cascades, other
Character transfers, Filter Bank algorithms, full Phaser audio and complete original qualification of the new per-lane LFO
integration remain open. Control Smooth Mode and remaining nonzero unmapped
fields also require separate semantic review; a no-op setter alone does not
prove that a stored field has no later consumer. Nothing here justifies enabling
all research FX or altering gain/limiting to hide the resulting regressions.

## Reproduction and retained evidence

`comparison/preset_control_semantics.py` contains the TI-specific recipes and
composes DSP Lab execution, workspaces, provenance and metrics. The new original
instruction checkers are CMake targets `ti2-velocity-controls-check`,
`ti2-phaser-controls-check` and `ti2-unison-lfo-phase-check`. Their usage strings
describe the required private original images/tables. Checkers do not link into
the synth. `include/virion/ti2_classic_phaser.hpp` is a bounded control/coefficient
model, not a shipping Phaser replacement.

Small scalar evidence and source/input hashes are indexed by
[`docs/validation/ti2-control-semantics.json`](../validation/ti2-control-semantics.json).
Private receipts remain under `private/preset-control-semantics/` and
`private/preset-feature-audit/semantics-followup/`. An initial tool-timeout attempt
completed no Unison capture; its incomplete protocol and exact-owned cleanup
receipt are retained separately. Build-path/link-fixture mistakes are likewise
retained as setup failures, rather than musical test results.

Owned test binaries, objects and generated audio were removed after each case.
Original inputs, shared libraries/resources and release/rollback artifacts stay
untouched. These checks used the existing editable DSP Lab development
environment; immutable-pin/package and complete SDK/ARM qualification remain
required before release. No main push, plugin installation or restart occurred during those measurements.


## Source integration checks

The subsequent user-requested integration preserves main
`c414703034c62670bac2172f59c6cafd411a79b1`, including its newer Classic LFO3 and
F1-cutoff modulation correction. Eight native test families pass. The O2 MPC
adapter passes its full missing-resource fixture and four actual-resource cases,
including all 256 factory presets, velocity metadata and the retained cutoff
carrier. The compact O0 fixture also passes with a freshly generated 2,064-slot
grouped profile and the preset-feature state case. Thirty-one native skin tests
and five catalogue tests pass. Existing 5,826 parameter indices and automatable
ranges are unchanged; four metadata parameters append. Derived read-only matrix
menus now include the recovered destination 88.

A fresh integration-base audit again checks all 2,902 eligible occurrences with
no checked mapping, snapshot, serialization, finite-output, material cutoff-clamp
or unsupported-destination errors. Its strict activation check still exits 2
for the documented processing gaps; this is not a full FX/parity pass. Initial
test-invocation mistakes and stale count/undefined-destination assertions remain
in separate receipts. Full SDK/ARM package, hardware and sonic qualifications
remain open; this source checkpoint performs no installation or restart.

A later clean integration preserves wavetable-display main
`a3db450f62998246c23c39d168cec3e5e0d1b97a`. It changes no native DSP or
parameter producer covered by the preceding checks. The 31 skin tests, five
parameter-catalogue tests and C++ filter-visual checks pass again on this tree.
