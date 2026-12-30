# Agent040 — original MAIN high-pass coefficient producer

Actual investigator `/root/agent040_main_highpass_coefficients`, exclusive
slot-b, staged baseline `cd2d759cd16ff76f9cf52e7f07de99a7ca263348`.
New owned headers, resource extractor, instruction/context checkers, native
test and report only. No Engine, existing filter, effects, Patch, schema,
Makefile, installation or device changes. Multi and external audio excluded.

`ti2_main_highpass.hpp` implements the original P594A8..594C7 generator with
MAIN's flagged P594CD..594D1 shape callback. Inputs are actual shared
X4F0BC, X1F04 and Y43, plus the two original 129-word curves at Y5988E.
They are not an authored high-pass knob, normalized gain or host Hertz.

The generator first performs the original saturated cutoff-plus-rate transfer,
then its nonnegative clamp. ASR16 and the A1-only LSL/full-accumulator ASR
preserve the table index and Q23 fraction. Both rows interpolate with original
MACR nearest-even transfer. The feedback difference saturates after the two
interpolations. The shape callback uses ordinary unrounded multiply transfers
for positive and negative feedforward words; the negative result is not simply
the negation of the already-floored positive result. Original Y34 gain is
retained separately from the three coefficient words.

Shared interpolation, floor/round and signed-word mechanisms come from the
published DSP Lab runtime pin. Curve layout, original source-cell semantics,
shape selection and processing order remain local. No generic filter kernel
or interpolation implementation is copied into Virion.

`Resources::parse` accepts only the complete typed binary format. Its extractor
authenticates the firmware hash and the actual MAIN/coefficient instruction
arguments before extracting the private curve/source/rate words. Payloads and
all raw contexts remain local. `Producer::publish` consumes an explicit actual
source-cell snapshot at the backend's original coefficient service epoch;
equal cells regenerate without clearing separate HP audio histories. Invalid
input leaves its preceding publication intact. It supplies no invented timer,
independent cutoff control or sample latency. The backend retains epoch/order
ownership. Production and binding allocate no memory.

`ti2_main_highpass_output.hpp::bind` binds an explicit source snapshot into
`word_output::Setup`, checking its actual rate word against the selected
44.1/48 kHz resource context. It does not silently convert host rate to a DSP
word or claim to update an already-running output runtime after source mutation.

## Corrected source ownership and existing helper

MAIN56557's literal cutoff pointer is shared external X4F0BC. In the original
loader and declared live cohort it aliases the program word at the same
address. That negative word plus either genuine rate word remains negative,
so the actual MAIN generator selects table index0 with zero fraction.
X1F04 supplies the original unity word. This is an actual source-cell result,
not an inferred 20 Hz control or guessed native cutoff.

The task's earlier suggestion that the existing entry-zero helper was an
approximation was unqualified. The final checker independently compares
`outputHighpassCoefficients` with the recovered producer and original
instructions for both actual rate contexts. **The existing helper matches
exactly for that declared MAIN cohort and is preserved unchanged.** The new
producer also covers explicit changed source words and fractional coordinates;
no defect in the existing helper is claimed from those interventions.

## Executed qualification

The final original-instruction checker uses seed400040 and one genuine DSP
MMU mapping, no stderr or emulator faults. It passes73,728 cases comparing
294,912 output/scratch words with maximum error0. Cases include the real private
curve, two rail-filled and six independently authored synthetic curves,
cutoff/rate/gain rails, fractional coordinates and both actual original rate
contexts. Synthetic curves are arithmetic interventions, not extra recovered
firmware resources. Native O2 warnings-as-errors/pedantic and UBSan pass source
laws, interpolation/floor asymmetry, invalid-state atomicity, real-sized resource
parsing/corruption/truncation, typed output binding and zero allocations.

The maintained read-only context probe boots the actual TI2 device at44.1 and
48 kHz. At each rate, both original DSPs have genuine MMU mappings and no
emulator faults. Four checkpoints per DSP cover boot, two held notes, real
CC7/74/1 traffic and note release. All16 snapshots agree with the authenticated
loader for both source cells, the true rate word, MAIN pointer/shape arguments,
the X/P alias and all258 curve words. Original audio remains finite and has
nonzero energy. These are bounded source/curve observations: the probe does
not compare untouched/repeated complete audio or all512 program bytes and
therefore makes no complete audio/readback equivalence claim.

The original generator runs with those verified source/curve contexts in the
instruction checker, separately from the read-only boot capture. Live mutation
outside this cohort is not ruled out. A backend must retain actual source-cell
publication and ordering if it supports another mutation epoch; it must not
invent authored automation for this literal cutoff source.

Reproduce with the pinned DSP Lab interpreter:

```
python research/check_main_highpass.py --firmware /path/TI2.bin \
  --original-source /path/gearmulator --original-build /path/build/reference \
  --dsp-include /path/dsp_lab/include --output /private/fresh-check.json
python research/check_main_highpass_context.py --firmware /path/TI2.bin \
  --recipe /private/reference-build.json --original-build /path/build/reference \
  --diagnostic-include /private/read-only-accessor-overlay \
  --output /private/fresh-context
python research/extract_main_highpass.py /path/TI2.bin --output /private/fresh-resource
```

The context probe uses the same inline read-only diagnostic accessor and sealed
original libraries as the established Character context probe. Existing
original headers emit90 compiler warnings; maintained native code is compiled
with warnings as errors. Initial failures retained privately include a short
tool timeout, a helper script shadowing Python's `inspect`, a C++ hex-token
spacing error, and a resource-parser header-size error. The parser and fixture
were corrected before final qualification. The sandbox interpreter's failed
MMU mapping is invalid reference evidence and is superseded by the final
mapped run. An incidental system-Python invocation lacked DSP Lab and produced
no admitted result; all qualification uses the configured interpreter.

Private receipts, raw snapshots, retained failure evidence, compiler/source
hashes and the818-byte maintained resource are copied to campaign
`private/ti2-completion-100/agent040/`. The interrupted run's exact seed/payload
were verified by hash before removal. All known owned disposable seeds,
binaries, objects and private import cache were removed, and successful DSP Lab
workspaces verified removal. The maintained private resource is intentionally
retained as the setup input. No firmware, curve, coefficient table or audio is
published. This does not complete the original Single source/scheduler backend,
other unsupported effects, streaming wrapper or hardware qualification.
