# Global input descriptor mixer

`ti2_canonical_global_input_mixer.hpp` implements P50565 and P50580 with the
existing native55440/55452 source providers. The global caller selects the
actual primary/alternate descriptors and copies both64-word input buffers.
The copy retains the original source strides, prefetches, raw multiply,
address/modifier updates and final M4/M6 restoration. Actual rings, reader,
bank, descriptor and input-activity words remain caller-owned physical memory.
Another descriptor requires a concrete native policy; it never becomes a
silent or guessed source.

The API is `process(Entry, Registers&, const Read&, Writes&, Calls&) noexcept`,
with `service50565` and `copy50580` entries and the supervisor's typed Result.
State, journal and value-owned dependency policy commit together. Missing
memory, unsupported providers/addressing, invalid inputs or capacity failure
preserve all three. Processing allocates nothing, executes no firmware,
advances no clock and performs no host I/O.

External X/Y aliases require the observed X-store-then-Y-read order within the
paired move. An initial read-before-store candidate first diverged at a valid
unwrapped55440 source crossing the input destinations. Reversing only those
native accesses matches the unchanged original across the full cohort. No
fixture, descriptor, failure case or exact threshold was dropped. The rejected
hypothesis, first mismatch and reversible correction remain private receipts.
Literal contract expectations were then corrected to the observed ordering,
plus a separate hexadecimal seed-offset arithmetic correction.

The maintained checker is `research/check_canonical_global_input_mixer.py`.
Native and original retain independent RAM through288 scenes and864 visits.
It covers primary/alternate/bypass,55440/55452, ring endpoints, bank/channel
coordinates, linear/multiple-mask callers, crossing input destinations, and32
explicit parallel-alias scenes. Every visit compares complete represented
registers and physical P/X/Y RAM, with original stack/loop/interrupt checks.
Original results never repair native state.

Native contracts additionally check the actual copied words, both observed
alias-order examples, final otherwise-unused prefetch, modifier restoration,
pending descriptor forwarding, bypass read suppression, late missing/capacity/
provider/input rollback and zero allocations. See the
[scalar receipt](../validation/ti2-native-global-input-mixer.json) for optimized
and sanitizer results. This is a callable native owner; complete ordinary
runtime activation, all-fallback removal, complete-preset fidelity and hardware
timing remain open. Private originals are preserved; completed disposable
workspaces/binaries and superseded prototypes are removed.
