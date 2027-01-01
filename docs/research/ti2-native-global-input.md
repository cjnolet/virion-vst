# Native global input processing

`ti2_canonical_global_input.hpp` implements PD84, P52231, P5212B and P530B6
with actual canonical RAM, complete data/R/N/M/raw56 register state, and an
ordered write journal. These are global-producer dependencies, not replacement
input signals or a newly selected ordinary playback path.

The filter executes both 64-word channel passes, seven multiply/accumulate
terms, actual modulo-three history rings and modulo-seven coefficients. It
preserves parallel prefetch/store ordering, history pointer publication,
signed24 transfer limiting and restoration of M0/M1/M4 from the caller's M2.
In particular, the input prefetch occurs before the current output store;
it must not be rewritten as a conventional textbook biquad loop.

Attenuation uses the original fractional multiply and six-bit shift for both
channels, including the final cross-buffer prefetch. PD84 makes the actual
filter/gain decisions and forwards the first pass's pending writes into the
second pass. P530B6 clears the X flags while preserving their prior raw words
in the Y halves of the long-word scratch records. The processor synthesizes no
PCM, coefficients, histories, clock or peripheral events.

The API is `process(Entry, Registers&, const Read&, Writes&) noexcept`, with
`scratch530B6`, `filter52231`, `attenuate5212B` and `serviceD84` entries.
Registers and journal commit together on success. Invalid entries/registers,
missing inputs, unsupported addressing and journal exhaustion leave both
unchanged. Processing performs no allocation, locks, I/O or firmware execution.
Caller-owned memory/modifiers and ordinary arithmetic mode are preconditions.
Complete SR/SSH/LA outputs and interrupt interleavings remain outside this API.

The maintained checker, `research/check_canonical_global_input.py`, compares
256 scenes and 1,024 retained visits against the original interpreter. Native
and original keep independent physical RAM; neither receives post-visit state
from the other. Each visit checks complete represented registers and physical
P/X/Y RAM, plus original stack/loop/interrupt boundaries. The cohort includes
signed full-range inputs/coefficients, history aliasing and all three pointer
phases, linear/multiple-mask callers, bypass/enable/gain decisions, all four
entries and repeated history updates. It requires exact agreement.

The native contract covers literal half-scale filtering and unity attenuation,
actual prefetch results, late second-channel/prefetch failure rollback, pending
coefficient aliasing, disabled-path read order, capacity/invalid-input rollback,
long-word publication and zero allocations. An initial expected-value assertion
incorrectly treated fractional coefficient0x400000 as unity; the firmware
comparison already passed. Only those literal expectations were corrected.
The failure and correction remain retained, with no native arithmetic or
reference-threshold change. See the
[scalar receipt](../validation/ti2-native-global-input.json).

This adds an actual native global input owner. It does not activate ordinary
canonical streaming, remove Hard4/Tape Delay approximations, or establish
complete-preset fidelity or hardware timing. Completed disposable reference
binaries/workspaces and superseded prototypes are removed; private originals
and the active dependency environment are preserved.
