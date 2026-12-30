# Investigator080: canonical Comb memory

The explicit original-word Comb selector4 path now operates on actual delay
descriptors and shared heap words. It retains the original 27-node order,
including the mono feedback temporary shared by both channels, recursive
subvector scheduling, descriptor cursor publication, reader history/activity
stores and the final dry/wet joins. It does not substitute bounded processing
after a canonical-memory failure.

The numerical composition remains Virion-specific. Signed integer transfers,
interpolation, circular addressing and fixed journals come from the published
DSP Lab dependency. This work qualifies against revision
`034a2c5e5a0253810a9564d0ea55ba8e38944d13` through the existing immutable consumer environment; it adds no DIV
dependency or alternative infrastructure.

## Ownership and integration

`ti2_filterbank_comb_memory.hpp` accepts the supplied contiguous compiled R3
records, explicitly backed buffer windows and actual executing-DSP context.
Only small record/buffer snapshots are value-owned. Allocated rings remain in
the canonical `HeapWords` aperture. Contradictory buffer aliases, missing words
and inconsistent geometry fail explicitly. Buffer tails consumed by the
original pipeline require backing as well.

One ordered 8192-entry journal preserves stores across both channels and all
nodes. `staged()` is a partial lookup of actual writes, which can be forwarded
into a later owner without exposing stale cached words. Native MAIN/POSTMIX
integration forwards Comb stores through EQ/Phaser, Classic Chorus, Classic
Delay, Classic Reverb and Raw511, and refreshes heap-backed small windows after
later stores commit. Publication waits until POSTMIX succeeds. The bounded Comb
API and its conservative memory checks remain available separately.

`ti2_gain_buffer.hpp` preserves the original dry/wet-add record loads,
history-before-buffer stores, unity/pointer bypasses and prefetched input and
addend words. `ti2_delay_buffer.hpp` preserves reader activity-before-target
loads, pointer reloads and continuation-before-final-output timing. Its shared
nearest-reader addition was independently qualified by investigator078.
`ti2_delay_writer_buffer.hpp` binds the existing exact writer to an actual
compiled Comb record and forwards its own unpublished stores.

Fresh allocation, compiler and DMA actions remain explicit producers. A
supplied successful or null allocator outcome is distinct from a missing
outcome. The adapter does not manufacture payload words, directory changes or
asynchronous completion. The complete original graph oracle uses actual
retained allocations; native tests separately check these explicit outcome
contracts.

## Evidence

Both production `-O2` and `-O1 -fsanitize=undefined` checks use the authenticated
local firmware and actual original interpreter, with genuine MMU setup,
zero word error and empty stderr. The fixed seeds and exact native/original
recipes are maintained in `research/check_filterbank_comb_memory.py` and its
three C++ reference checkers.

| Original check, per build | Cases | Compared words |
| --- | ---: | ---: |
| Dry/wet-add aliases, record overlap and bypasses | 32,768 | 134,217,728 |
| Interpolated reader aliases and actual descriptor0 nonnull witnesses | 768 | 503,318,016 |
| Complete Comb graph, 12 supplied layouts | 3,072 visits | 1,016,145,936 |
| Total | | 1,653,681,680 |

Complete graph cases cover 2–128-word vectors, both rate words, dual banks,
retained histories, original scheduler subdivision, input/output aliases,
ring-backed intermediate buffers and compiled records inside the heap. Checks
include the full supplied heap, compiled records, all80 Y words, output and
explicit scalar stores. No gain or time fitting is used.

Nine affected native suites pass in both builds. New ownership tests cover
independent small-state copies, zero processing allocations, explicit
allocation outcomes, retry, missing memory and discarded staged visits. The
endpoint test compares five 16-vector cohorts with an independent reference
that commits Comb before running the remaining effects. Four stale-memory
controls change output, while the disjoint control preserves it. The combined
Comb→EQ/Phaser→Chorus→Delay→Reverb→Raw511 cohort checks output, the entire heap,
retained record/buffer state, context pointer lifetimes and late POSTMIX
rollback.

The final structural check also rejects noncontiguous R3 snapshots: the original
scheduler advances R3 through these exact compiled records. This validation was
followed by the complete Comb oracle and all nine native suites in both builds.
The final predecessor owner/callback pair check rejects either incomplete pair
before mutation; both ownership and endpoint suites, plus the complete Comb
oracle, were repeated in both builds after that admission change.

## Limits and cleanup

These are exact component and explicit endpoint checks, rather than complete
preset playback, a live compiler/service timeline, listening acceptance or MPC
performance qualification. The final mapped-memory reader cohort is separate
from development cases that requested high addresses outside the supplied
aperture and were rejected before original execution. No equivalence is claimed
for those unmapped cases; missing memory remains an explicit error.

Firmware, extracted resources and raw private provenance stay ignored and
local. DSP Lab workspaces removed the seeds, resources and disposable binaries
after each final run. Owned disassembly listings were removed after preserving
their hashes, scalar recipes and maintained native/original sources. Small
failure receipts retain the rejected contexts and test-harness corrections.
No installed plugin, device or other agent's active work was changed.

See the [validation receipt](../../validation/ti2-completion-100-agent080.json).
