# Agent053: original primary oscillator control receivers

Actual investigator `/root/agent053_primary_receivers`, exclusive slot-b,
staged baseline `8e22c2c02f5bada42909a2ad2e8a01606fb24fa3`.
This implements the actual dispatched raw17–26,31,33 receiver laws in
`ti2_primary_control_receivers.hpp`. No Engine, Patch, schema, effects, source
frontend/processor or shared DSP implementation is changed. The existing
original source checker gains an optional, separately identified receiver
cohort; its default recipe and random draws remain unchanged.

## Canonical state and exact controls

The owner updates the caller's existing `part_control::PartSnapshot` directly.
Controls are positive signed24 Q16 words in `0..0x7fffff`, including the
fractional interval above authored127. These are audible **dispatched**
coordinates, not pending Control Smooth targets. The scheduler remains
responsible for dispatch time. Metadata must match each original callback.

- Raw17/22 Shape and18/23 Pulse Width retain P1B9's two fractional MACs and
  its actual saturated word transfer, including the near128 upper endpoint.
- Raw19/24 Wave Select preserve their integer-selector history on fractional
  edits but still publish the descriptor selected by the actual dispatched
  coordinate. P4FD14/2F compare before a parallel X0 reload; their following
  conditional transfer uses the reloaded **base** address. Values above the
  table reset to row0 rather than clamping to row64. At raw64, retained
  accumulator fractions matter: only exact64 and64.5 read the literal final
  neighborhood record; other raw64 fractions reset to row0. The resource
  contains that actual65th neighborhood; no waveform is invented for it.
- Raw20/25 Coarse Pitch retain the original16..112 clamp, signed octave
  reduction, private twelve-semitone curve and fractional interpolation.
- Raw21/31 Key Follow retain endpoint expansion, centering and ASR arithmetic.
- Raw26 Fine retains both its centered Xpart10 and separately interpolated
  Ytarget-minusA outputs, plus the real P1A8 interpolation scratch publication.
- Raw33 Oscillator Balance updates the original mix-pan coefficients, source
  gains and dependent subsource target. It scans the actual physical-count
  prefix, updates only matching part owners, preserves each retained Yvoice23
  sign, and saturates the actual55FE4 revision increment. Old/unrelated parts
  and every other physical word remain unchanged.

The private authenticated resource contains original waveform descriptor pairs,
pitch/fine/amplitude curves and X/Y mix coefficients. It embeds no executable
firmware in the maintained source. Typed size/header parsing, input/resource/
metadata checks and missing late physical-owner checks reject atomically.
Physical pointers must identify stable canonical rows for the supplied original
part-identity scan. Processing allocates nothing and infers no native frequency,
phase, sample clock, source gain, constructor state or additional random seed.

## Original qualification

`research/check_primary_control_receivers.py` uses the pinned published DSP Lab
`69f0dfbd2f60086074c1f6837e28a5ae7e06eb76` installation, its original word/
interpolation primitives, provenance and disposable workspaces. Firmware SHA256:
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
Run with `--firmware`, `--original-source`, `--original-build`, `--output`.
OsTIrus must provide its genuine MMU mapping; final runs have one successful
mapping per checker, empty stderr and no diagnostic faults.

Both optimized and UBSan original runs compare **225,214,464 words exactly**:

- 32,768 raw receiver visits compare all722 part X/Y words, all5,500 physical
  X/Y words and both global scratch/revision words:203,948,032 exact words.
  All128 authored bytes, every receiver, explicit high fractional boundaries
  including7F0001/7FFFFE/7FFFFF, random fractional values and persistent64-edit
  histories are included. Actual physical scan counts vary1..55 with retained
  other-part owners, negative/positive histories and saturation endpoints.
- 16,384 continued vectors execute all12 original raw setters, the literal
  P72F/P566C6 frontend and P430 source body. The equivalent native composition
  compares21,266,432 part, source, physical, descriptor and cache words. All
  vectors have nonzero source output. It covers four retained visits per
  initialized case, source spans64/128/256/512, all64 ordinary waveform
  records, live saw/spectral/shape/pulse/coarse/fine edits and all three
  ordinary residual selectors. Source mix uses the actual raw33=0 primary
  endpoint; it does not bypass a selected source or fit output.

The continued cohort deliberately exercises Fine raw0..7 plus fractions,
Coarse63..66 plus fractions and neutral Key Follow96, within the existing
ordinary frontend's admitted pitch range. **Full-range receiver correctness
and this bounded audible continuation are separate claims.**

The preserved default original source cohort independently still compares
9,404,416 words over16,384 vectors exactly, with its original seed490049,
recipe and random-draw order. Native optimized/UBSan tests cover parser/header
bounds, waveform fractional retention and table/base boundaries, metadata
mismatch, invalid inputs, late-owner atomicity, same/other-part mix histories,
and12,288 allocation-tracked receiver visits with zero allocations.

## Failures, limits and cleanup

Retained initial receiver failures rejected two proposed waveform clamps:
raw65 revealed the parallel X0 base reload; raw64 fractions revealed the full
accumulator compare after the bit-clear. A first inspection script accidentally
shadowed Python's standard `inspect` module; renaming the private script fixed
that setup failure. No DSP threshold or numerical tolerance was changed.

A separate continued-source attempt with Fine raw62 produced original secondary
pitch457096 while the existing frontend admits at most320208 (`4E2D0`). Its
explicit `unsupportedPitchRange` rejection remains. The raw receiver's output
was already exact; the original P8F5 higher-pitch continuation still requires
implementation and qualification. Both failed attempts and the restricted
continuation's explicit recipe remain recorded. No frontend guard was relaxed.

This closes these12 literal dispatched receiver laws and their declared
ordinary continuation, not every oscillator receiver, higher-pitch processing,
advanced oscillators, full matrix ownership, automatic MIDI streaming or full
TI2 preset/audio parity. Raw36 volume, FM/ring/sync selectors, subsource controls
and further model receivers remain separate work. No hardware/ARM performance,
two-DSP lifecycle, wrapper or complete-instrument claim follows from this test.

Private scalar receipts, reproduction recipe and failures are retained under
campaign `private/ti2-completion-100/agent053/`; the public scalar index is
`docs/validation/ti2-completion-100-agent053.json`. Every owned temporary seed,
resource and compiled executable was removed by DSP Lab after its run. Private
raw disassembly and the inspection import cache were removed after recovery.
Firmware and user resources remain untouched. No commits, push, installation,
device activity or dependency changes occurred.
