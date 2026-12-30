# Agent081: literal HyperSaw model 1 source

This supplies the fixed-word HyperSaw source graph and its admission API.
The firmware model table at P567C9 has count 7; its model 1 entry P567CB selects
P569F9. The extractor authenticates those words. Model1 is not inferred from
the existing floating oscillator or the UI label.

The graph uses the actual thirteen-port mapping in P565D6/P565EE. Pitch,
density and spread are ports 0/1/2. Cross-Sync is port 4, corresponding to
X566B6 or X566BD, and output is buffer port 12. Port 3 is unused by HyperSaw.
Internal source unity comes from actual X1F04; the output port is not an
amplitude control. The common advanced descriptor producer from agent076
supplies the current control words.

The source follows the literal order:

1. Copy Cross-Sync, curve the common Sub Mix and warp the control pitch.
2. Produce the working frequency and split its DC gains with P5BB68.
3. Curve spread, limit/curve/slew density and distribute the actual table
   pitches/gains, preserving full accumulator fractions.
4. Prepare the retained impulse buffer with P57F24.
5. Run the first saw and then the eight P54E0B conditional admissions.
   Each conditional stores the current gain and tests its full sum with the
   previous gain. A zero sum skips every remaining higher saw. A previously
   active saw therefore receives its final zero-gain visit.
6. For each admitted saw, produce the base/warped periods and paired gains,
   then execute P58015's initialization, period-change rescaling, Cross-Sync,
   alternating sub stream and original impulse-table writes.
7. Integrate with P57F73 into the actual distinct or identical output buffer,
   retaining the DC accumulator, previous sample and literal tail length.

The nine internal saw histories are independent of outer voice Unison.
They use the canonical FX Y4A/Y4B and X54146 owner, not primary-source X4C000
and not a per-instance random generator. Skipped saws preserve their state and
consume no random draw. The source stages FX changes and publishes only on
complete success.

Source::service borrows canonical primary Scratch.Y34, Y35, Y57F0F and
X1F16. The last is the second shared DC-frequency output of P5BB68. The caller
supplies the actual prepare-history address used for Y57F0F. State copies own
only the original source histories; they own no second canonical random pair.
Explicit actual temporary/output buffer identities must agree with the supplied
buffer aliasing. Partial buffer overlaps reject. The compiler/allocator must
supply valid, disjoint or identical buffers and actual descriptor addresses.
No allocation success, missing ROM table, sample tail, physical port or phase
seed is synthesized.

constructPorts reproduces the five actual distribution, slew, prepare,
event and integration constructors. Conditional relocation and the complete
outer graph compiler remain with their canonical compiler owner. The source
supports original 64/128/256/512 vector spans, explicit Y27 offsets, Y1A impulse
geometry, Y1B head and Y1E impulse gain. It performs no allocation, file I/O,
locking or floating computation during service. Invalid calls preserve source,
buffers, result and every borrowed owner.

The shared original P59234/P59260 producer now lives in
ti2_advanced_control_descriptors.hpp. Wavetable2 consumes the same helper.
The producer preserves the DSP register shift's low six bits, including signed
working-pitch edge cases. Signed arithmetic, division and interpolation
mechanisms remain DSP Lab APIs.

## Qualification

Each O2 and O1+UBSan build passes two independent original cohorts with
22,222,848 exact word checks and zero error per cohort. Both require genuine
MMU mapping and empty interpreter stderr. The generated cohort has no actual
live context. The second reuses 16 previously recorded Y43 rate words, with
generated remaining controls/buffers; these are not full live source snapshots.

Per cohort:

| Question | Population |
|---|---:|
| Density limit/slew, curves and distribution |65,536 vectors|
| Frequency/period, pitch warp and paired amplitude |65,536 vectors|
| Actual constructors |13,312 calls|
| Dense/sparse, synchronized/free, held period edits |16,384 event visits|
| Cold/warm preparation and integration |8,192 paired visits|
| Coherent retained source graph |2,048 visits|

The coherent generated cohort executes 9,039 conditionals, 1,849 skips and 9,238
saw visits. The sampled-Y43 cohort executes 9,019 conditionals, 1,880 skips and
9,187 saw visits. All retained event/prepare/integration/conditional histories,
full buffers, current coefficient outputs, FX pair, Y34/Y35 and X1F16 agree.
The original's self-modifying comparison opcode is represented by its actual
period-equality branch condition; native processing maintains no executable
firmware image.

Native synthetic/private-resource suites exercise both model 1 lane bindings,
resource guards, copies, rollback, actual buffer identities, shared publication,
cold single-saw random draw count, the retained final zero-gain higher-saw
visit and 512 allocation-tracked held-control visits with zero allocations.

Agent076's complete maintained O2/UBSan regression also passes after the common
pitch extraction: generated plus 24 actual-context Wavetable cohorts, exact
audio/phases/selectors/shared stores/descriptors/constructors and both native
resource modes.

This is a qualified explicit source component. Automatic source dispatch,
allocator/compiler ownership, full advanced P72F frontend, quality/outer Unison,
MIDI/voice scheduling and the normal renderer still require their integration
gates. No normal playback or whole-preset parity is claimed. Final immutable-pin
qualification awaits publication of the shared DSP Lab divider.

## Rejected assumptions and cleanup

The investigation corrected the legacy buffer's inferred ten-sample shift:
actual P58015 uses explicit Y27/Y1B, while its first initialization touches the
unoffset input+15 word. The MAC power-of-two immediate 2 is a quarter-scale
operand. The cold prepare marker is long-immediate 16, and its retained tail is
16+Y1A, distinct from the 2*Y1A impulse loop. An initial manual graph scheduled
all nine nodes; inspection found the conditional chain, and final qualification
executes the actual P54E0B branches. Intermediate all-nine results establish
only their isolated node cohorts.

Private failure/provenance receipts retain these findings and compiler/fixture
corrections. The rejected sandbox shared-memory fallback is not qualification.
Firmware, resource payloads, interpreter binaries, seed images and disassembly
text are private/transient. DSP Lab workspaces remove seeds/resources/binaries
after every completed run; owned disassemblies and superseded detailed receipts
are removed after scalar consolidation.
