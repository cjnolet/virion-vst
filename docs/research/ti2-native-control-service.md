# Shared control queue and per-voice replay

`ti2_canonical_control_service.hpp` implements the complete CPU bodies for
P51A80, P0C1C, PBFB and PC0E on the canonical register state and ordered physical
memory journal. The global service clears the actual shared flags and selects
the primary queue. The ordinary service visits sixteen actual seven-word
records in firmware order, resolves each part, respects owner and quantized-mode
gates, applies the original signed shift and target comparisons, and executes
the real CB4 receiver dispatcher. A callback's queue and owner changes are
visible to subsequent reads. No separate captured Controller bank supplies
state to this processor.

PBFB copies the actual primary queue into the secondary bank with the original
AGU steps and returned registers. PC0E applies the real load/enable gates,
publishes the executing owner, and runs that secondary bank. All four entries
share `process(Entry, Registers&, const Read&, Writes&, Result&,
const ReturnStack* = nullptr, std::optional<unsigned> previousLoopAddress =
std::nullopt) noexcept`. `Result::callbacks` counts completed native CB4 calls.

The caller owns actual physical memory, register/modifier history, current
arithmetic mode and timing. Incoming stack/LA context is forwarded through the
real DO and CB4 call frames when supplied. Unknown context remains unknown;
receivers requiring unavailable context reject. The processor checks actual
DO/callback stack capacity and forwards pending X/Y external aliases. Invalid
inputs, missing memory, unsupported callbacks/addressing and journal exhaustion
preserve State, journal and Result. Processing allocates nothing and performs
no firmware execution, peripheral advancement or host I/O.

Variable ASL uses DSP Lab's maintained raw56 accumulator/condition primitive.
The native owner consumes its N/V conditions before the target comparison;
it does not infer descending motion from a wrapped accumulator's sign alone.
The qualification includes shift-count boundaries, low-six-bit selection,
upper bits, signed24 extrema, zero increments, increasing/decreasing ramps,
completion, owner/quantized skips and actual linear/multiple-mask addressing.

The maintained original checker is `research/check_canonical_control_service.py`.
Its independent native/original RAM is retained through 2,944 visits in 736
scenes. The initial 512 scenes use the actual CB4/store callback; 128 additional
scenes use the retained TI2 Saturation and Hold descriptors. The final 96
exercise snapshot-to-replay histories and independent replay gates, with the
same real receiver fixtures where admitted. Every visit compares complete
canonical State and physical P/X/Y memory, with original SP/SC/LA/LC and
pending-interrupt checks. Original results never repair native memory.
This does not qualify every receiver/rebuild branch or arbitrary interrupts.

The native contract additionally checks late record and callback failures,
unknown callback rejection, pending queue forwarding, exact snapshot
publication, primary/secondary separation, suppressed reads, DO/callback stack
limits, capacity rollback, unchanged error outputs, and zero allocations.
The [scalar receipt](../validation/ti2-native-control-service.json) distinguishes
optimized, sanitizer and broader build evidence. Completed disposable binaries
and workspaces are removed; local firmware and licensed resources remain private.

The existing projected playback adapters have not been removed by this change.
This complete-register processor is needed by the native global/voice runtime,
whose ordinary streaming composition is still incomplete. Hard4 and Tape Delay
also retain their documented playback approximations. This is not engine-wide
fallback completion, original-preset audio qualification, or hardware timing.
