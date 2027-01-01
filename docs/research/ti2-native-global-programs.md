# Selected-program global control

`ti2_canonical_global_programs.hpp` implements P560D8's complete ordinary CPU
body: read the actual selected part, resolve its retained program through P24C,
apply the original mode6/7 and retained-program exclusion, load the real program
context through P5430B, and enter the existing native E04 control graph owner.
It preserves the preceding comparison across the parallel X0 move. A failed
or absent graph policy never becomes a successful empty graph.

The API is `process(Entry::selected560D8, Registers&, const Read&, Writes&,
Calls&, const ReturnStack* = nullptr, std::optional<unsigned> la = std::nullopt)
noexcept`. It returns the supervisor's typed Result. The caller owns the live
physical part/program banks, graph policy, actual R7 and any needed SSH/LA
context. Registers, ordered journal and value-owned dependency policy commit
together. Invalid inputs/context, missing memory, unsupported graphs/calls or
capacity failures preserve all three. Processing allocates nothing and advances
no peripheral clock.

The reference checker, `research/check_canonical_global_programs.py`, keeps
native/original physical RAM independently through 512 scenes and 1,536 visits.
It covers null selections, mode boundaries, the retained-program skip, loaded
and unloaded context identities, real program snapshots, on-chip/external part
identities, linear/multiple-mask callers, and actual E04 phase/geometry/cost
processing. The supplied graph lists contain actual original E1E graph-end
nodes. All represented registers and physical P/X/Y RAM are compared exactly,
along with original SP/SC/LA/LC and pending-interrupt boundaries. This cohort
does not qualify arbitrary graph policies or interrupt interleavings.

Native contracts also check late geometry read failure, pending mode forwarding,
retained/null/mode gates, graph/dependency-state rollback, capacity/context/input
rejection, and zero allocations. The
[scalar receipt](../validation/ti2-native-global-programs.json) records optimized
and sanitizer evidence. The broader global-producer program iteration and
arpeggiator call are still separate work. No ordinary Engine streaming or
engine-wide fallback completion is claimed.
