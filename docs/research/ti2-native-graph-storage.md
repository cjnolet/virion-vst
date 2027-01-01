# Native graph-storage CPU composition

`ti2_canonical_graph_storage.hpp` implements the complete returned CPU/register
bodies of P54C2A, P54C72 and P54D3F, and composes them into the builder's actual
P55196/P551A2/P551AA/P551C2 phases. The original RAM handler tables must match
their recovered native handlers. Unknown handlers, missing definitions and
original DEBUG capacity paths reject atomically.

The processor uses the original definition/reference census, scalar/vector
reuse and conditional scalar rules, global-cell deduplication and initial
publication. P551AA obtains actual linked storage from P53B71. P551A2 uses
the original geometry helper. It does not substitute portable buffer geometry
or successful allocator callbacks.

The sanitized reference comparison passes 546 cases and 572,541,060 exact
checks with zero differences. It checks full physical P/X/Y, every R/N/M,
data word and accumulator, caller depth and loop return fields. Cases cover
all eight handler classes, all thirteen supported geometry shifts, conditional
and reusable storage, repeated references, globals, and zero-count allocation
and initialization. Native contracts also check late missing-word, capacity
and handler-authentication rollback and allocation-free processing.

Run `research/check_canonical_program_supervisor.py --graph-storage` with the
same firmware/interpreter arguments as [builder budget selection](ti2-native-builder-budget.md).
The native contract is part of `ti2-completion-test`. Scalar evidence and
frozen hashes are in [the validation report](../validation/ti2-native-graph-storage.json).

These phase bodies do not by themselves complete the builder dispatcher,
main-loop ownership or ordinary Engine activation. Frontend qualification
remains separate.
