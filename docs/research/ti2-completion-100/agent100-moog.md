# Investigator100: canonical Moog processing

`ti2_canonical_filter_voice.hpp` implements the actual P4FFD2 call, including
A3E state loading, current coefficient/resource reads, P5013A self-modifying tap
selection, the shared Y4A/Y4B RNG, nonlinear P50073 processing and the original
Split/post-filter operations. A4B writeback is an explicit `marshalState` visit,
matching its original caller boundary. No native floating filter is substituted.

The call carrier is the shared `canonical_registers::State`. Callers provide
actual R/M/N words, X0/X1/Y0/Y1 and signed56 A/B. Arithmetic comparisons qualify
all these register outputs, memory words and code patch sites. Flags and stack
are caller-owned and absent from this carrier. The entry is ordinary SR0; the
component does not infer an arbitrary processor scaling mode.

The public functions `processMoog`, `processMoogCore`, `selectMoogTap` and
`marshalState` consume a current canonical `Read(Space,address)`, the shared
8192-entry journal, and an explicit `Advance(address,signedDisplacement,rawM)`
address policy. Missing words, unavailable addresses, unknown executed tap
instructions and journal exhaustion fail atomically. Reads observe earlier
staged stores. Actual stores may initialize absent writable words. Processing
allocates nothing and owns no secondary history or immutable curve snapshot.

Both indexed register-relative addresses and postincrements use the actual
modifier policy. P50179/P50184 advance R6; a linear source cursor does not
necessarily return to its beginning. External P/X/Y share one journal key, so
P500B0/B4/B8/BD writes retain their real code/RAM alias. A publisher with an
emulator opcode cache must invalidate it through its actual P-write service.
The supported processing-count contract is1..512, with the original optional
one-pole loop requiring a separately present positive Y4856E count.

The [component record](../../validation/ti2-completion-100-agent100-moog.json)
compares the original interpreter with current mutable tables, all four tap
locations, X/Y outputs, external aliasing, linear/circular/multiple-wrap and
upper-byte modifier inputs, actual indexed addressing, source prefetch and
register endpoints. Native checks cover sparse reads, actual selector stores,
copying, complete-call allocation behavior and late/missing/capacity rollback.
These are component checks, not complete program construction, normal renderer
activation, full-preset audio parity or device-performance qualification.

The existing `AnalogState` adapter now preserves the original ASL15 signed56
wrap before limiting to a word. Its former arithmetic fails the same original
cohort at the first literal-extreme test; the corrected adapter matches every
output and all five retained histories. Initial mask extraction and synthetic
external-alias fixture mistakes, and the first indexed-modifier mismatch, are
retained in private evidence. No reference failure or cohort exclusion was
used to hide an implementation difference.

The shared full-register AGU cohort currently uses DSP Lab1.2.0.dev9 in an
isolated editable development installation. Its immutable published-pin replay
remains a parent integration requirement. The earlier explicitly configured
linear/circular cohort uses published4c2807e. Firmware, tables, disassembly and
all temporary binaries remain private; DSP Lab workspaces remove run scratch.
