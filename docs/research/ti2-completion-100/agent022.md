# Agent022: original live biquad denominator

Implemented original P595BD–P595F0 with R4=0 as callable
`virion::ti2_filterbank::denominator(frequency,resonance,shape,rateWord,tables)`.
All controls and results are original signed24 DSP words. The result contains
Y3B (`f1`) and Y3C (`f2`). Shape is validated but only supplies later feedforward
helpers, so cannot change these two outputs. Caller retains control cadence,
rate selection and lifecycle. No sampled coefficient fixture or approximation
is used. No Engine, Patch, audio graph, build or shared DSP file was modified.

The recovered composition uses the original 26×129 resonance surface at P59990
and 129-word frequency curve at P5A6AA. Both coordinates preserve the DSP's
LSL-on-A1-only then full56-ASR semantics: integer address stays unchanged and
low24 is halved to nonnegative Q23 interpolation weight. Each original MACR
rounding boundary remains separate, using DSP Lab's existing integer transfers.
The maximum resonance row has zero fractional weight, so the unused adjacent
row read is omitted without changing the result. Runtime requires no allocation.

`research/extract_biquad_denominator.py` requires original firmware SHA256
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`,
reconstructs the original loader through existing DSP Lab adapters and validates
instruction anchors before extraction. It writes a private 10487-byte resource
and provenance receipt. Resource SHA256 is
`296a40873f13779e9085f2e67dcf576cc91ce087ac27be4663006088de7b4f2a`.
The setup parser checks exact size/header/version/counts, truncation and trailing
bytes; firmware identity and full payload SHA verification live in extraction
and provenance receipts, consistent with existing resource adapters. The parser
alone does not cryptographically authenticate arbitrary supplied bytes.

Validation: `research/check_biquad_denominator.py` compiles the maintained C++
checker against local OsTIrus's original DSP interpreter. Seed 220595 exercises
100000 contexts at each original 44100/48000 rate word: 225 signed edge and row
boundary pairs followed by random signed24 frequency/resonance/shape. All
400000 output words match exactly; fingerprint 3602218922, maximum error zero.
The qualified run reports one successful MMU setup. The initial sandbox run
reported `shm_open failed`; it is retained as invalid, not accepted as proof.
No full-instrument, two-DSP, live-readback or hardware claim follows from this
isolated helper check. Agent020 owns the joined controls/numerator/cascade check.

Reproduce using `shared-runtime-dsp/.venv/bin/python` with firmware positional
argument and `--original-source <private/gearmulator> --original-build
<build/reference> --dsp-include <dsp-lab>/src/dsp_lab/include --output
<private/fresh-receipt.json>`. If shared-memory mapping fails, rerun with the
required sandbox permission; the wrapper rejects that failure. Build uses C++17,
O2, Wall/Wextra/Werror and the original three static DSP libraries. Full compiler
argv, source/header/binary/seed hashes and diagnostics are in private receipts.

`tests/ti2_biquad_denominator_test.cpp` passes with address/undefined-behavior
sanitizers, including malformed resources, stream truncation/trailing data,
synthetic constant-surface signed-domain boundaries and invalid input rejection.
DSP Lab `audio_workspace()` removed all owned binaries, original memory seeds
and extracted table scratch after each run. Only small private JSON receipts
remain; no firmware, tables, captures or audio are public or staged.
