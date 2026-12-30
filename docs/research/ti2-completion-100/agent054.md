# Agent054: original dynamic matrix source and target service

Actual investigator `/root/agent054_matrix_word_sources`, exclusive slot-a,
staged baseline tree `50ab1cb83a5a9a9daa202cd81143bf96683d327f`.
This implements the original C79 and37B matrix service on the canonical
`PartSnapshot` and `Expanded` owners. It is a qualified component with an
explicit destination callback boundary, not complete matrix audio integration.

`ti2_matrix_word_source.hpp` executes the six dynamic slot callbacks before
the two assigned LFO callbacks, in original order. Each source masks its low
nine bits, clears the twenty shared notification marks and updates its own
retained source cache. The six dynamic slots each have three destinations;
the two assigned LFO paths each have one. The twenty routes read their actual
signed coefficients and target offsets from the current canonical part.
Shared offsets alias the same retained target rows. The implementation reuses
agent026's `MatrixTarget` for signed48 retention, signed source differences,
negative publication clamping and actual signed24 transfers. It preserves
revision55FE4, the active-source marker, old-source scratch, source publication
scratch and the saved original part pointers.

All twenty-one dynamic source bodies are implemented: the four envelopes,
three LFOs, velocity, release velocity, keyfollow, expanded random, the part
pitch word, unipolar LFOs, two constants and four note-indexed waveforms. The
private forty-entry source map authenticates callback identity and separates
event-driven controller sources from dynamic source callbacks. ENV3/4 are
actually the last two source-table entries; assuming all seven envelope/LFO
sources are consecutive was an initial rejected extraction hypothesis.

The key-wave AND retains the original accumulator extension. Negative note
or note-offset sums therefore access X48390..9F, rather than the ordinary
private X48490..9F wave table. The note-minus-five case can reach this path at
MIDI notes0..4. Those preceding cells are supplied as explicit live executing-
DSP context; the processor never substitutes a frozen loader neighborhood.
Missing required physical or negative-note context rejects the transaction.
Random and part-pitch sources read their live canonical expanded/part cells,
including changes made by an earlier destination callback in the same visit.

`source_owner::serviceMatrix` composes the existing original envelope/LFO
service with these matrix callbacks and publishes source state only after the
whole matrix transaction succeeds. Its matrix gates must match the actual
canonical part. Ordinary `service` keeps rejecting selected matrix branches
when those owners are absent. `ControlOwner` and the normal Engine gain path
are not silently promoted to a complete original matrix renderer.

The destination policy receives the actual descriptor, Q16 publication and
route index, together with staged part, expanded, global and source owners.
Its own mutable state must be value-owned and copied without allocation or
external side effects. Unknown destinations reject; no native floating sum
or substitute receiver is selected. The original no-op descriptor executes
its real behavior directly. Implementations of all other destination callbacks,
recursive destination/depth feedback and their full receiver/control ownership
remain separate qualification requirements.

## Validation and limits

`research/check_matrix_word_sources.py` runs the maintained interpreter oracle,
native transaction tests and existing source-owner/all-wave LFO regressions.
Final optimized and UBSan original runs each execute65,536 visits:32,768
independent states plus32,768 continued visits in64-visit sequences. They
compare53,411,840 canonical part, expanded, source and global words exactly,
with one genuine MMU mapping per run, no diagnostics and zero word error.
Every dynamic source body, target aliasing, signed/fractional histories, live
slot/amount edits, inactive gates, assigned LFOs and negative-note source
contexts are covered. The destination in this original cohort is the genuine
original no-op callback. These counts do not prove all destination algorithms.

Native O2 and UBSan checks cover malformed resources, source-mask boundaries,
callback ordering and source feedback, target aliases, missing-source and
unsupported-receiver rollback, and source-owner composition. A native callback
double tests the transaction contract; it is not original receiver evidence.
4,096 mixed transactions allocate zero times. Existing source-owner and051
LFO tests pass unchanged.

Firmware SHA256 is
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
DSP Lab is pinned to
`69f0dfbd2f60086074c1f6837e28a5ae7e06eb76`; its runtime integer/word APIs and
disposable workspace mechanisms are reused. The public scalar receipt is
`docs/validation/ti2-completion-100-agent054.json`. Private scalar receipts,
source hashes and the disassembly recipe are retained in the root campaign's
`private/ti2-completion-100/agent054/`; temporary binaries, seed images and
raw disassembly are removed. The failed key-wave counterexample and corrected
trace remain recorded. No audio, device operation, commit or push occurred.

This component does not qualify complete P5648D receiver/audio continuation,
Filter Repeat, every destination's lifecycle and reentrant effects, normal
streaming integration, complete TI2 preset equivalence, MPC cost or hardware.
Multi and external audio remain outside the user's requested scope.
