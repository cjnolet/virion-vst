# Preserved experimental source

These are reproducible **research patches**, not applied runtime changes. The
user stopped the campaign and requested that improvements be committed. This
archive preserves useful implementation work without silently enabling results
that remain mixed or incomplete. `index.json` records exact source hashes.

All patches target frozen source
`d9c96be309d9a58b734d651cb3dacbe2ee7d5ec8` or the dependency noted below. They
must be reviewed/rebased before use with the combined correction commit. Do not
apply every patch together: some are alternative or overlapping experiments.
No new dependency pin, wrapper profile or production default is enabled here.

| Files | Dependency and status |
| --- | --- |
| 018 unison | Against frozen source. Includes synthetic policy tests. Runtime/prototype outputs agree across 116 presets; 49 change and 67 stay exact. Level errors improve in 48 and spectra in 43 changed cases, while all 49 waveform residuals worsen. Ten clipping-indicator increases remain. Phase/allocation/absolute VCA mapping remain open. |
| 021 phaser | Against frozen source plus investigator 006 v2 phaser admission. Original-word static phaser opt-in; external private resources and the separately frozen DSP Lab header revision are required. Eight-condition study retains all 29 adverse regions. Several intervention responses improve; Float24/lifecycle/full fidelity remain unqualified. |
| 022 lane bridge | The plain bridge patch targets frozen source; the `after-018` variant applies after 018. Mixer association only. Explains under 1% of the Stp spectral regression and worsens other cases. Retained for causal research, not accepted as an overall sound improvement. |
| 059 nominal delay | Against frozen source. Scoped Classic Simple nominal-time fold, tested separately from static depth. Bounded 48 kHz ring/PCM throughput is qualified. Thirteen authored spectral and 17 release-level adverse results remain; no new clipping observed. Does not implement the missing modulation depth or establish complete startup/feedback/other-rate fidelity. |
| 078 volume 01 through 05 | Apply in numeric order against frozen source. Raw metadata, exact bounded word core, explicit default-off stage profile, receiver and independent endpoint. Donky becomes audible with its authored modulation; null controls stay silent. Native update traversal is an experimental policy, not a recovered scheduler. Active-effect rounding/nonlinearity/rail differences remain; full wrapper snapshots and topology are unqualified. |
| 080 external delay | Against frozen source. Default-off admitted-vector/tap core and null Effects callback. No automatic Engine waveform provider is connected. Exact bounded operator tests plus optimized/UBSan checks passed; 12-preset four-arm results establish default-off compatibility only, not enabled sonic improvement. |

The 078 control test takes explicit external resource arguments. The 080 test
source additionally requires the **private**, uncommitted
`captured_delay_vectors.inc` fixture. That fixture is deliberately excluded;
this test is a retained reproduction entrypoint, not part of `make test`.
No captured test payload is embedded in this archive. References in comments to
captured coordinates describe external test dependencies, not universal laws.

The 080 default-off core passed 574,646 assertions under optimized C++17 and
undefined-behavior sanitizer builds with its private fixture, including 512
captured read operands and eight persisted histories. The original detailed
receipts, resource hashes, failed attempts, reference-validity gates and every
adverse comparison remain in the campaign's ignored private directory. Those
tests were run on isolated sources, not on this archive combined with every
other candidate. Investigator 081 found no additional justified source fix;
its passive instrumentation remains private.

Private firmware, disassembly, extracted tables, captured state vectors,
original preset payloads, reference audio and bulk traces are not committed.
The capture infrastructure itself is maintained separately in DSP Lab commits
`aae090cac2bfc1d872089e052720e5e676a06263` and
`61e80314bce986a19a0383a3faf4b20e0e51e585`.
