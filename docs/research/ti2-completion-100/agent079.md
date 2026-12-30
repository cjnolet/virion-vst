# Investigator079: original VariSlope 9–11

Actual investigator `/root/agent079_varislope_original`, exclusive slot-b,
baseline tree `280f0f0c44765a811e8e46e34d1a5f80fc610d57`.

This implements the original LP 9, HP 10 and BP 11 Filter Bank programs in the
explicit original-word API. It does not route to the historical fitted BP
response, change native Patch/schema/Engine controls, or claim complete normal
preset playback. The existing imported selectors already identify these
models; the new work supplies their exact processing and typed admission.

The wrappers at 57A85/57B32/57BDF register templates 57A8B/57B38/57BE5. LP/HP
bodies span 165 words before the terminator, including their four port
declarations; BP spans 142. The private
extractor validates their nodes, six audio sections, two retained cooldown
joins, two full-amount joins and the MAIN's actual in-place stereo arguments.
Descriptor payloads are interpreted by initializer arity rather than executed
as instructions. Original initializer checks verify reordered arguments,
cleared four-word audio histories, zero cooldown state, pointer advancement
and unchanged surrounding output words.

Three stereo sections use the maintained DSP Lab signed24/Q22 recurrence.
Original control design remains in Virion: pole/slope maps, fractional table
reads, the 5AB72 slope/resonance pair, 5AC42 nonlinear LP/HP weights, BP's
rounded ShapeRight adjustment and distinct 5960E feedforward generator. The
private 3,665-word resource contains original curves/neighbor words and the
existing denominator surface. No recovered table data is committed.

Section 2's zero-amount cooldown gate can skip the entire remaining graph;
section 3 then retains its old counter and histories. A nonzero amount reloads
the actual X1FA7 word. At amounts at/above 0x7FFFF0, the coefficient subgraph is
skipped and the preceding row is reused. Partial/zero-amount tails regenerate
their actual coefficients while active. The test checks both visited and
unvisited histories/counters after every vector, without resetting on edits.

Mix and the named Resonance coordinate have no downstream audio dependency in
these templates. Their copied/derived front-end words are not treated as a
wet bypass. ShapeRight supplies the LP/HP nonlinear resonance control and BP's
rounded initial slope adjustment. Native null controls cover the unused
coordinates; original topology/authored coordinate sweeps retain those nodes.

The class accepts explicit validated resources, actual Y16=1/X1FA7 context,
actual Y43 rate, typed stored coordinates and in-place stereo words. Consumed
frequency/shape/slope coordinates cover the original nonnegative signed24
word domain. This does not assert that every mathematical coordinate is emitted
by every automation producer. Resource provenance remains the loader's
responsibility. Missing resources/contexts, wrong selector/rate or invalid
coordinates reject atomically. No host clock, default table word, PRNG, fitted
coefficient, float conversion or implicit allocation is substituted.

`word_output::Runtime` admits the three authenticated bodies, owns each graph's
separate histories and executes it before Distortion/Chorus/highpass. The
actual executing context is required only when that prefix executes. Failed
later POSTMIX visits preserve all graph state and caller output, and dormant
visits preserve counters. Copies and retained control edits allocate nothing.
The ordinary control wildcard includes the new native test; its fixture-header
dependency is explicit in the Makefile.

Every executing coefficient producer also exposes its actual Y34 and Y38–3C
writes as `CoefficientWrites`. VariSlope's optional `producedScratch()` is
absent before the first successful visit. The runtime appends
`Result.filterbankCoefficientWrites` only when that visit actually executed;
dormant results contain no write, and later failures preserve the caller's
previous result. This is an explicit producer write-result, not another
canonical DSP-global owner. Original comparisons check every returned cell.

The existing XFade 5–8 `XFadeProcessor::generate` gains a source-compatible
optional output pointer for the same six cells; it changes that output only
on success. Its original coefficient/sound cohorts and native failure-path
checks remain exact. Applying these results to the unified executing-DSP
scratch owner remains the caller's integration responsibility.

## Supported correction exposed by cooldowns

The first native graph gate rejected a valid LP cooldown at test 16. Its
second-stage denominator produces positive f2; the existing XFade numerator
explicitly required f2≤0. The rejection and diagnostic receipts are retained.
The correction extends the same original P59674 helper to both signs and wraps
its band-term ASL8/add/sub at full56 before publishing signed24 words.

A separate 65,536-context original numerator cohort per model exercises signed
weights/f1/f2, including wrap/saturation. Legacy XFade 5–8 original cohorts and
their native contracts verify the earlier supported domain remains exact.
The old positive-f2 rejection assertion is replaced by valid-domain and
explicit full56 wrap checks. No numerical acceptance threshold was relaxed.

## Qualification and limits

The maintained checker composes actual original node entries over relocated
private argument/storage fixtures, preserving constructor order, conditional
branches, shared coefficient words and the MAIN's proved in-place alias
pattern. It is a component instruction oracle, not an untouched complete
firmware MAIN render or a new generic compiler implementation.

Each model receives 128 authored-coordinate cases, 128 held/zero/full transitions,
and two independent 65,536-fraction sweeps around stored 3F/7F. Odd axis
permutations cover every low 16 value on the dense input axes. Component vectors
2/4/8/16/32/64/128 exercise recurrence and countdown geometry; the remainder
uses the actual 64-word MAIN size. Tests preserve phase order and exact words,
with no fitted gain, alignment, normalization or relaxed tolerance.

Generated table-rate contexts and 16 read-only two-DSP 44.1/48k Y43 observations
are separate cohorts. Those observations authenticate Y43 only: Y16 comes from
the identified bootstrap, and the tested reload values are explicit independent
scalar inputs. They are not full live-global/host timing qualification.

Final O2 and UBSan receipts, scalar totals, source hashes, private resource
hash, commands and diagnostics are retained under
`private/ti2-completion-100/agent079/`. The public scalar report distinguishes
original instruction tests, synthetic native contracts and private-resource
native mode. All original runs require genuine MMU setup, zero emulator faults
and empty stderr. Native tests cover all three selectors, late rollback/retry,
retained conditional state, copy isolation, dormancy, resource corruption,
unused controls and zero render allocations.

Automatic graph compiler/resource scheduling, complete control/matrix source
ownership, normal plugin playback, cross-module canonical scratch publication,
ARM/device cost and hardware/listening acceptance remain broader integration
requirements. Those limits do not add exceptions to the user's Single-mode
scope. No install, device action, commit or push occurs in this work.

The [maintained scalar report](../../validation/ti2-completion-100-agent079.json)
records 163,500,740 exact VariSlope comparisons per build, including
100,689,216 audio words across generated/actual-rate cohorts.
The same builds pass all eight affected native suites, both synthetic and
private-resource VariSlope modes, and original XFade 5–8 regression cohorts.
These totals count comparisons in the declared separate cohorts, not unique
hardware captures or complete presets.
