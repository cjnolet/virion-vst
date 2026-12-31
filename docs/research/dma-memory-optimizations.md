# Native memory-span validation and Reverb copies

This change reduces work in two existing native TI2 owners without changing
their arithmetic, resource ownership or publication timing:

- Canonical memory validates initialized spans a presence-bitmap word at a time,
  checking partial first/last words separately. Unknown memory and spans crossing
  separate on-chip/external banks retain their original rejection behavior.
- Reverb skips its initial scratch-ring copy when a complete backing-memory
  refresh will overwrite that ring. It still performs the full refresh, validity
  checks, preceding-write overlays and transaction publication. Unbacked and null
  paths retain their original copying behavior.

No hardware DMA API or new DSP Lab dependency is introduced. This does not switch
additional scalar consumers to borrowed spans or implement sparse ring commits.

## Evidence

The prior isolated arm64/Apple clang 21 component experiment used eight
alternating AB/BA pairs per case, with fresh fixtures and 32 warmup operations.
Median trial-average elapsed time for a 64-frame backed Reverb visit was
29.987 → 29.154 microseconds (-2.8%). The unbacked control was effectively flat
(14.002 → 13.977 microseconds). These are synthetic native component observations,
not a measured whole-plugin CPU improvement or MPC hardware result.

The 512-word checked-read experiment fell from 0.849 to 0.025 microseconds, but
that experiment changed both the access API (scalar reads to a borrowed span)
and bitmap validation. **That percentage is not the effect of this integration**:
this change only optimizes validation of existing initialized-span borrows.
Concurrent development was active; no quiet CPU window or hardware-counter
measurement establishes a DRAM-bandwidth bottleneck.

[Component measurements and raw pairs](../validation/dma-memory-components.json)
retain the historical build dependency and affected baseline header hashes. The
two baseline headers match main at integration base `84da63c`. The focused
integration tests use main's unchanged DSP Lab pin, `22502a6`.

Seven affected native suites pass optimized and UBSan builds: canonical memory,
Classic Reverb, Classic Delay, word output, canonical startup, waveform-cache
service and resource completion. Added coverage checks 296,448 span-presence
queries against the checked scalar API, and rejects an invalid backing-ring word
before verifying exact Reverb retry against a fresh scratch owner. Existing
tests retain independent copies, aliased effect allocations, late rollback,
completion-event behavior and processing-allocation assertions.

[Integration receipt](../validation/dma-memory-main-native-updated.json) contains commands,
source hashes, results and scratch cleanup after integration onto `ca355fa`. The
[earlier receipt](../validation/dma-memory-main-native.json) retains the checks
before main advanced. Reproduce with the interpreter holding
the repository's pinned dependency, a checkout path and a fresh report path:

```sh
python research/check_dma_memory_optimizations.py /absolute/virion /absolute/new-report.json
```

The larger experiment's compressed-fill proposal depends on the canonical DMA
owner still under development and is not included here. Indexed journals also
remain experimental: copying the larger index regressed a small-transaction
fixture by 176.5%, so they are not substituted globally. No claim of additional
TI2 feature completion or sonic parity follows from these memory optimizations.
