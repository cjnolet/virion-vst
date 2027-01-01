# Native builder workspace ownership

`ti2_canonical_builder_workspace.hpp` implements P551CC/P5520D using the
canonical high allocator and actual retained cursor words. Its five pools have
128, 4000, 400, 80 and 200 words. Exhaustion or missing canonical memory rejects
the transaction; no replacement pool or successful null allocation is created.

P55222 is a staged release. Each step performs one actual P53BDC call and
returns complementary resource-manager, RAM-journal and peripheral-command
publications. The executing owner must serialize these publications with real
peripheral events. Returning from the CPU routine leaves genuine DMA ownership
pending. No IRQ or completed callback is invented by the native processor.

The CPU comparison passes 512 initialization/reset scenarios and 536,886,272
exact checks under UBSan. The release comparison passes 24 allocating calls,
24 five-pool releases, 24 idle calls, 120 genuine DMA IRQs and 24 CPU reclamation
visits, with 327,165,552 exact checks. Both compare full physical P/X/Y and
returned R/N/M, data and accumulator registers, with zero differences and zero
native processing allocations. Release and IRQ boundaries also check caller
depth, LA/LC and the actual DMA register publications.

An earlier release fixture contained overlapping free intervals. A later
comparison omitted manager-owned free-table fields when checking the CPU
journal against the resource view. Both failed attempts are retained privately.
The corrected comparison publishes both complementary views and checks their
complete RAM result against the original. Production resource logic and
comparison thresholds were unchanged.

Use the maintained `research/check_canonical_program_supervisor.py` command
with `--builder-workspace` or `--builder-release`, `--force-interpreter`,
`--ubsan`, and the firmware/original-source/original-build/output arguments
described in [builder budget selection](ti2-native-builder-budget.md).
The native contract is part of `ti2-completion-test`.

These components do not complete the builder's other phases, main-loop
ownership or ordinary Engine activation. They do not qualify additional
frontend controls. Scalar evidence and source hashes are retained in
[the validation report](../validation/ti2-native-builder-workspace.json).
