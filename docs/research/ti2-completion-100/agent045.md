# Agent 045: TI2 deferred resource completion

Implemented the original single-DMA0 resource allocator/completion component and connected it to `work_retirement::Owner` at its final fallible step. This closes the configured component's previous `unsupportedResourceCompletion` and `unsupportedResourceDma` exits. Unconfigured owners keep their explicit unsupported behavior. This is component qualification, not complete Engine integration, full-preset fidelity, hardware DMA timing, or an audio parity claim.

## Recovered behavior

- P53B0F/P53B23 low/high free-interval allocation, checked P53B38/P53B54 allocation, and P53B71 payload-plus-header allocation/linking.
- P53B8C sorted 192-entry free-bin insertion and original one-neighbor coalescence. Compaction executes one copy even at the inactive tail. At full capacity the following read aliases live X53B03/04; that alias is modeled explicitly without an out-of-bounds native read.
- P53C3B initialization of the actual 329,539-word heap, including the loader's unused free-table epoch. The private resource parser validates fixed geometry and versioned metadata. Extracted bytes remain private.
- P53BEB CPU-service-before-append, actual Y4D payload clearing on DMA arm, original short-header skipping, DB5 interrupt chaining, and P53C24 completed-header poisoning/reclamation.
- Fixed metadata and a borrowed resource heap. No allocation during retirement, allocation, service or DMA completion. Reclaimed native directory slots are reusable; actual original heap header words remain poisoned.

OsTIrus transfers this fixed-source DMA payload when armed; IRQ completion happens later. The native component follows that data policy and requires an explicit `DmaToken` completion event. It does not infer elapsed cycles or manufacture host-time completion. Its `dma.control` describes issued/logical event state, not a continuously clocked hardware register. Stale native tokens are rejected.

## Integration contract

`BootResource::parse(bytes,length)` accepts the private 1,202-byte setup resource. `initialize(state,boot,HeapWords,sourceY4D)` is cold setup only: no configured manager, pending DMA, or live directory. The borrower owns heap lifetime and serialized access; initialization touches the original heap and clears only queue head/tail/busy. Original cursor, scratch and DMA context survive.

The owner exposes `publishResourceContext(originalR3, sourceY4D)`, `allocateResource(payloadCount, originalChain)`, `serviceResources()`, `resourceDmaToken()` and `completeResourceDma(token)`. Counts and addresses are original 24-bit word units; payload allocation adds the original two-word header. Setup through `originalStateForSetup()` can call the initializer before processing. Callers must provide the real call-site R3/Y4D context and corresponding completion event. Fixed directory capacity is explicit; invalid geometry, missing identities, cycles, capacity exhaustion and stale events fail without partial borrowed writes.

All metadata is planned before changing borrowed heap data. Retirement invokes resource completion after its other fallible identity/list/physical operations. A later missing chain identity therefore leaves work state, counters and earlier resource payloads untouched.

## Qualification

Pinned DSP Lab: `69f0dfbd2f60086074c1f6837e28a5ae7e06eb76`. C++17, Clang, `-Wall -Wextra -Werror -pedantic`. Native resource completion, legacy work retirement and canonical budget-owner tests pass with `-O2` and with UBSan (`-O1 -fsanitize=undefined -fno-sanitize-recover=all`). Tests include allocation probing, whole-retirement failure atomicity, stale tokens, malformed private resources, cold boot, full-bin aliasing and 100 allocation/free directory-reuse cycles.

The final original-firmware checker (seed 450045, one valid MMU mapping, no stderr) passes **156,534,304 exact compared words, maximum error 0**:

| Cohort | Cases |
| --- | ---: |
| Free intervals, including 1,024 full-table alias cases | 33,792 |
| Low/high/checked allocation | 32,768 |
| Header-chain allocation | 32,768 |
| Defer/append | 32,768 |
| Independent CPU reclamation | 32,768 |
| Genuine DMA IRQ delivery | 1,980 |
| Persistent post-IRQ CPU reclamation | 1,980 |
| Configured full P5457D retirement | 2,048 |
| Original P53C3B heap initialization | 4 |

The checker executes original firmware and the original OsTIrus DMA engine. DMA issue registers, every free-table row (including inactive rows), queue/scratch cells and borrowed heap words are compared. Full retirement also checks saved work/program/list fields. This is not native DMA clock emulation.

Run `research/check_resource_completion.py` with explicit firmware, original-source/build, DSP include and fresh output paths. `research/extract_resource_completion.py` regenerates private setup resources from the original; never commit those bytes. Native tests are maintained in `tests/ti2_resource_completion_test.cpp` and compose the existing retirement fixture/allocation probe.

## Failures and harness interventions

All failed receipts are retained privately. Early cases exposed the inactive-tail do-once copy and full-table live-cell alias; those findings corrected the native algorithm. Compiler failures were signed/unsigned checker comparisons and an unsupported attempt to assign the emulator's compile-time JIT setting. A native boot test initially borrowed a range extending beyond the original aperture; the corrected test keeps guard words outside the borrowed range.

Later full-retirement mismatches were harness contamination: direct `Memory::set(P)` vector replacement did not invalidate the emulator JIT, so stale compiled interrupt vectors survived independent-case cleanup. All probe program writes now use `DSP::memWriteP`, and actual event acceptance is observed by removal of the real pending DMA flag, including opaque JIT execution. Independent-case cleanup disables/drains the old transfer and acknowledges old flags through a temporary fast NOP vector **before installing new case data**. Persistent cases use genuine original DMA completion and the original DB5/RTI vector. No native timing rule was changed to match these interventions. Expanded passing receipts supersede, but do not erase, prior attempts.

## Retention and cleanup

Final source and scalar validation are maintained. The root campaign's ignored `private/ti2-completion-100/agent045/` contains the unique receipts, reproducer scripts, private setup resource/provenance and source-hash manifest. Every compile/oracle run used a DSP Lab `audio_workspace()` and its receipt confirms workspace deletion. No firmware, extracted words, snapshots or audio are published. No commit, push, plugin installation or device operation was performed by this agent.
