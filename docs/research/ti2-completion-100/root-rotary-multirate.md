# Rotary multirate helper recovery

This root-owned work implements the original setup P5B2CA, restore P5B309,
sampler P5B3E7 and join P5B48F, with their four constructors. It does not add an
investigator identity or complete Rotary's remaining graph. The maintained
implementation is `ti2_chorus_multirate.hpp`.

Setup and restore operate on the executing DSP's explicit Y16, Y20–27, Y2D/2E,
Y43–45 and Y5B2B6–BE words. P018E copies seven actual geometry words from the
eight-word-stride private table. Neither an exponent formula nor a host block
size substitutes for that lookup. The unused Y5B2BD word survives both helpers.
The selector is an actual supplied word; Rotary's loader binds X1F0E. The
qualified count range is 0–9, including literal integer and Q16 encodings.

The sampler preserves two independent history words per original node. Its
interpolating branch retains full accumulator precision, ties-to-even rounding,
word-transfer clipping and the original feedback order. Its direct branch
starts at the addresses prepared by the kernel and reads actual post-vector
neighbors. It is not replaced with a prefix copy. The join retains the actual
stride and signed prefix displacements. Constructor argument factories preserve
the source/destination words and append exactly two zero histories only for the
sampler constructor.

The caller supplies actual linear M0/M1/M2 modifiers, geometry lookup and X-space
read/writable callbacks. Unknown modifiers or missing rows/buffer words reject
explicitly. Buffer helpers return fixed DSP Lab write journals and the next
histories; they publish no memory themselves. Their own writes forward before
external reads, preserving in-place and overlapping ports. The containing graph
commits writes and histories with its complete successful transaction. Failed
calls preserve caller state and result. Processing allocates nothing, locks
nothing and introduces no additional host buffering; the original filter phase
and histories remain part of the algorithm.

Both O2 and UBSan pass **73,498,624 exact comparisons per original cohort**:
131,072 setup/restore pairs, 4,096 sampler/join pairs over complete 8,192-word
buffers, and 2,048 sets of all four constructors. These include fractional
selectors, signed prefixes, full signed sample words, overlapping ports,
constructor footprints, retained state and final buffer pointers. The separate
sampled cohort supplies 16 recorded Y43 words from two DSPs at 44.1/48 kHz;
other globals and buffers remain explicitly generated. It is not a complete
live node-entry capture. Portable synthetic native tests check exact tie cases,
missing-tail rejection, failure atomicity and zero allocations.

Initial reference-fixture failures are retained privately. The first assumed a
one-sample minimum geometry row; the actual minimum row has two samples. A
follow-up fixture selected count 9 with an exponent 8 row and was rejected by
the checked lookup. Corrected fixtures use actual rows and valid count/row
pairs; the zero-error thresholds and kernel arithmetic were unchanged.

Run `research/check_chorus_multirate.py --help` with owned firmware and original
libraries. Firmware, geometry words, generated memory seeds and disassembly
remain private; disposable binaries and buffers are removed. The
[scalar receipt](../../validation/ti2-completion-100-rotary-multirate.json)
records source hashes, separate cohorts and limits. Full Rotary topology,
normal playback scheduling and hardware qualification remain required.
