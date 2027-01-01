# Relocated oscillator records in the TI2 work graph

The original P5513D call emits the P565BA work template at X1F67. The
P54C2A census and P54C72 physical pass must run while this graph is still the
master. P54D3F initializes its allocated globals. P543D0 then copies the
X1F68 words to the actual linked allocation published at X1F88 and points R3
at the new work block. The original P0F59 reads the first runtime PC from
that block and advances R3 to the first argument. This order matters. The
first unbound execution reached its threaded successor but retained a
symbolic output operand, so it did not supply a valid audio-buffer witness.

Using a frozen, authenticated local TI2 loader and matching debugger-off
interpreter archives, the Classic-first and Wavetable-second control matches
the final values at addresses touched by 205 native physical-binding stores
and 98 original master-to-live copy words. The table shows the retained
invocations and the actual next dispatch after each significant boundary.
Addresses are for this allocation and code relocation only.

| Boundary | Offset from X1F88 | Relocated PC | R3 at entry |
| --- | ---: | ---: | ---: |
| Original work prefix P563DD | 0x00 | 0x13CD | 0x800A6 |
| Classic copy P56798 | 0x0B | 0x1434 | 0x800B1 |
| Classic successor, gate P54EAC | 0x0E | 0x141B | 0x800B4 |
| Wavetable first node P59234 | 0x14 | 0x1447 | 0x800BA |
| Wavetable successor, gain P5AF5F | 0x2D | 0x15E9 | 0x800D3 |
| Gain successor, gate P54E0B | 0x32 | 0x125D | 0x800D8 |
| Original second source prefix P56421 | 0x5F | 0x166C | 0x80105 |

The original code copied at the first and later voice entries begins with
the actual instructions at P563DD and P56421, respectively. The witness
compares seven and six copied words. The original threaded successor
addresses come from the live allocation. A sentinel or forced return never
replaces the actual successor.

## Controlled retained comparison

Four repeat visits exercise both source invocations independently of the
preceding voice-control nodes. The controlled cohort starts each invocation
with linear modifiers and SR0x300. The Classic port receives an explicit
64-word probe with two lookahead words. The Wavetable port uses identity zero
and the original loader's resident P5FB87 waveform. It has no synthetic
decoded table. Explicit working pitch changes between visits. The
Wavetable's real gain successor executes directly with retained history and
steady, zero, and reversed target values. Original and native memories
receive the same declared controls and evolve independently once initialized.

| Check | Result |
| --- | ---: |
| Classic and Wavetable source visits | 8 |
| Wavetable-to-gain continuations | 4 |
| Exact X/Y words compared per boundary | 917,504 |
| Total exact X/Y words | 11,010,048 |
| Nonzero Classic and Wavetable output words | 256 each |
| Nonzero gain output words | 255 |
| Wavetable phase and mixer-history changes | 4 and 3 |

Both sources reach their actual R3/R5 successors. The phase and gain stores
remain in the live allocation. The original master retains its initial phase
and gain-history words, including the gain constructor's minimum-word
initialization sentinel. The checked scope excludes full audio parity,
normal Note On scheduling, active decoded-cache generation, and whole-graph
native execution.

## Original-selected work path

The same live graph also runs from the original P0F59 through the relocated
P563DD body, with initial PART, physical voice, LFO callback and buffer
geometry provided by the fixture. The original prefix produces the actual
Classic buffer and Wavetable descriptor controls. This comparison copies
original memory once at the first threaded gate. The native gate, source and
mixer steps then run independently and must reach each real R3/R5 successor.

Ten boundaries match all 917,504 X/Y words each. They cover five gates, both
source invocations, and the gain, gain-add and X-to-Y mixer stages.
The Classic and Wavetable outputs contain 510 and 512 nonzero words,
respectively. The fixture uses the plain mixed route, which bypasses the gated
P5B075 multiply. M6 stays linear at the observed boundaries. The original
P56421 body and P0F60 completion unwind the original stack. The focused
native comparison ends at the beginning of the relocated P56421 body.
Separate original checks exercise P5B085 multiply and P567B7 copy with
active signals and aliasing. They pass 256 cases and 655,360 exact X/Y
comparisons per build at O2 and under UBSan.

## Complete Engine work call

The optional Engine comparison begins with the same prepared PART and live
graph immediately before P0F59. It initializes the Engine with the
authenticated primary, LFO, envelope, noise and matrix resources. The
single-transaction Engine call reaches the fixed journal limit at P0F60 and
returns capacity with the caller context and journal intact.

The staged Engine path completes all 16 steps with both compiled sources and
8,513 published journal entries. After the complete original call returns,
all 1,048,576 compared P/X/Y words match, including the final voice and ring
state. This passes at O2 and under UBSan for the prepared Classic and resident
Wavetable lane pair.

The high-mode transition cohort starts one step earlier at P543D0, with
current/previous modes three and five. Native and original allocate the same
new live block and copy the original master. The staged native path completes
17 steps and 8,619 stores. The complete P/X/Y image and final R3/R5 match.
The original master remains unchanged. The one-transaction call records the
same capacity failure with unchanged initial context. The staged comparison
passes at O2 and under UBSan.

## Dual Wavetable work call

The dual-Wavetable cohort changes both constructor selectors and the two
live PART model fields to model two. Both lanes use original resident wave
zero. They share the relocated executable PC but retain distinct cursor
positions and phase histories. The original call reaches P72F and P566C6
once each and bypasses P430. Both phase histories advance and all 512 words
in the source mix are nonzero.

The original P543D0 transition copies 120 work words. The Engine's
single-transaction P0F59 call publishes 5,953 stores and matches the complete
1,048,576-word P/X/Y image and final R3/R5 at O2 and under UBSan.

The separate constructor inventory verified 256 original graph shapes across
all 64 source pairs and four flag combinations. It matched 77,439 emitted
record and continuation checks and found native handlers for all ten
non-source work constructors. Runtime qualification across source pairs,
real-time note admission, host audio and hardware execution remain separate.

## Host playback boundary

Desktop and MPC still call the ordinary Engine renderer. The resident-zero
reference confirms that TI2 reads this waveform immediately. Enabling the
same readiness in ordinary Virion exposed a different first-vector phase for
both checked presets. TI2 uses the live shared Y4A/Y4B random state, while the
ordinary Engine starts from its fixed seed. The host default remains on its
existing path until the live startup, note and cache scheduler can supply the
original state through the native graph. The resident readiness candidate
and its two causal comparisons remain local.

The focused Engine, supervisor, source and resource-backed oscillator tests
passed. The broader native `make all test` run reached its 600-second limit
during the OSC3 transition test, so it does not qualify the complete suite.

## Replay

Use the exact DSP Lab pin in `requirements-dsp-lab.txt` and the matching
debugger-off original archives whose provenance identifies `FORCE_INTERPRETER`.
Fresh receipts are private. The recipe snapshots the compiled source and
headers in a DSP Lab workspace, validates firmware/library provenance, and
removes all temporary binary and loader products when the run exits.

```sh
python research/check_canonical_compiled_work.py \
  --firmware '/private/Access Virus TI.bin' \
  --original-source /private/gearmulator \
  --original-build /private/matching-interpreter-build \
  --output /private/fresh-compiled-work.json
```

The genuine local MMU mapping is required. A sandbox failure that causes the
interpreter to fall back to a different memory implementation invalidates the
run. No firmware, sample arrays, or extracted resources belong in the repo.
Add `--engine` for the complete Engine comparison or `--ubsan` for the
undefined-behavior-sanitized build. Use `--engine --transition` to start
before the high-mode work allocation and `--engine --dual-wavetable` to
exercise the two compiled sources.
