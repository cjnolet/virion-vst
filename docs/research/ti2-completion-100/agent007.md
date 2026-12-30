# Agent 007: Control Smooth graph cadence and secondary replay

Implemented `include/virion/ti2_control_cadence.hpp`, composing the original
word scheduler from agent 001. It supplies validated graph layouts, a primary
service work marker, independent secondary replay banks, and the signed raw
musical-clock admission adapter. It contains no firmware images or extracted
tables. Engine, host, schema and UI files were not changed by this agent.

## Recovered behavior

The graph setup at P530C4/P530F5 derives the span, mask, half-span, ordinary
control shift and extra-span count from explicit graph coordinates. The global
loader supplies `(Y16,Y28,Y29)=(1,64,6)` and the global service path writes shift
4 before primary ordinary consumption. A preceding voice graph can leave shift
7; carrying that value into the global service would be incorrect.

`primaryService` returns whether an ordinary callback actually ran, including
a callback that retires its record. This matches the original work marker;
looking only for remaining active records loses that case.

P0BFB copies all 112 primary queue words to the secondary bank only when the
primary work marker is nonzero. A zero marker preserves the old secondary
history. Secondary ordinary consumption before subsequent part subspans also
requires the signed service gate word to be at most 126. Its physical ownership
has not been established, so the API does not label it a part index. A replay
bank owns its copied state and never advances the primary scheduler. Suppressed
service still consumes its corresponding audio span.

P51A93..P51AA7 admits musical service when the signed pulse plus primary-reset
word is nonzero, then honors either reset. Opposite signed words can cancel;
an unconditional boolean OR would change the original behavior. The adapter
accepts original raw clock words and does not invent their tempo/transport
producer. Musical and note services remain primary-owner operations.

## Verification

The native test passes with production-style O2 warnings-as-errors and UBSan,
including zero processing allocations. The original-instruction checker passes
with actual DSP MMU mapping: 612 layout words, 8,400 copied words, 147,168
secondary/unchanged-primary words, 465 callback sequences, and 459 signed
musical-service combinations. Callback interception executes the original
C44..C47 epilogue so retiring callbacks retain the correct work marker.

The maintained `comparison/control_smooth_cadence_probe.py` uses DSP Lab's
existing capture API with a read-only diagnostic overlay. At one verified NOP
site, 56311, it observes 1,544 records per DSP, per mode: exactly four records
for each of 386 callbacks of 256 frames. Both DSPs and modes On and Quantise
yield 6,176 records, all with graph tuple `(1,64,6)`. This qualifies a 64-frame
global service span for the observed 48 kHz execution. Calibration passed at
44.1 and 48 kHz, but actual cadence capture was only at 48 kHz.

For each mode, untouched original, repeated untouched original, and observed
original have identical entire WAV hashes and identical initial/final
512-control readbacks. All runs have two MMU mappings, zero emulator faults,
and finite, nonsilent output. The stock JIT reports a delayed observed PC at
5384B; the explicitly requested single site disambiguates the observation.
These observations do not establish instruction-retirement or exact sample
timestamps.

Retained unsuccessful attempts cover sandbox MMU allocation, relative include
paths, ambiguous multi-site delayed-PC observations, and the initially omitted
callback epilogue. The final qualified protocols retain the original numerical,
audio, readback and MMU gates. No threshold was relaxed.

## Integration limits

Use one coordinator-owned primary scheduler, preserve authored targets, and
apply ordinary and replay callbacks through recovered receiver ingress. Agent
006's `Ingress::dispatchWorkingCurrent` provides that callback boundary without
rewriting authored targets or primary records. Secondary banks can replay
independently per bank, but cannot substitute for primary ownership.

Engine/host integration, complete native startup/history epoch qualification,
and the raw musical pulse/reset producer from tempo/transport remain open.
These component and original-reference checks do not establish complete patch
audio parity, hardware performance, or physical TI2 measurements.

Private scalar receipts and the reproducible validator are in
`private/ti2-completion-100/agent007/`. DSP Lab workspaces removed owned objects,
binaries, traces and audio, including failed attempts. Reports retain scalar
summaries and bounded initial observations; audio is not retained. No commit,
push, plugin installation or host restart was performed.
