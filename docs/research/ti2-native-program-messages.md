# Native TI2 program messages and smoothing records

`ti2_canonical_program_messages.hpp` supplies actual54FF0 controller reception,
55991 program-parameter dispatch and55AA5 scratch-record allocation. The shared
Engine exposes `processTI2CanonicalProgramMessage`. The original MIDI router's
matching-program fan-out can now call this native owner; the declared original
comparison exercises that join with unchanged firmware handlers. Complete
ordinary MIDI-to-audio activation and engine-wide fallback removal remain open.

The owner reconstructs controller63/62 parameter selection, controller38
fine-value history, both controller6 data-entry laws and ordinary7-bit ingress.
It implements selected-program resolution, bidirectional live descriptor
search, actual current/loaded parameter apertures, code-word admission,
quantized immediate stores, native tail receivers, circular smoothing-record
search, stationary and in-progress retargeting, and new record insertion.
New records use the actual startup-owned559F9 node. Real53B0F allocation supplies
its replacement; no captured heap, invented address, silent allocation failure
or approximate ramp replaces that lifetime.

## API and ownership

```cpp
auto status = canonical_program_messages::process(
    entry, registers, read, programRead, writes, nativeReceivers, result,
    actualEntryStack, actualLoopAddress, maximumVisits);
```

The entry is `controller54FF0`, `value55991` or `allocate55AA5`. The full
represented register State uses signed24 data words and signed56 accumulators
with24 fractional bits. The owner reads current physical program descriptors,
linked records, metadata, scratch/free-list and code words, forwarding pending
journal writes first. Missing data fails explicitly. Program words control the
firmware's real zero/nonzero admission test; no firmware decoder/interpreter is
part of production processing.

`nativeReceivers` must be an allocation-free value policy that stages actual
native tail-receiver effects. The unchanged entry SSH/LA is forwarded because
the final dispatch is a tail jump, not an invented nested JSR. A receiver whose
required context or native body is unavailable must reject. This module does
not supply every possible global receiver or infer omitted SR/SSL state.

Registers, ordered writes, receiver policy and Result counters commit together.
A missing word/code, invalid address/state, unsupported addressing/receiver,
capacity or visit-budget failure preserves all four caller values. The visit
budget covers descriptor rescans, circular-list iterations and receiver calls;
it is not an instruction, CPU-cycle or host-sample clock. There is no allocation,
clock advancement, host MIDI delivery or immediate RAM publication here. The
only allocation represented by55AA5 is the DSP's canonical free-list operation,
which itself is an ordered native word transaction.

The full ordered journal ABI is retained. Existing/new record lifetimes and
cyclic descriptor/list protection are explicit. A real allocator exhaustion
rejects rather than substituting a successful callback or an arbitrary node.

## Qualification

The maintained original check uses authenticated TI2 firmware and the matching
FORCE_INTERPRETER/MMU implementation, with unmodified reference handlers.
Native and original RAM remain independent through three retained visits per
scene. It compares every represented R/N/M, data and accumulator output and
tracked physical X/Y/P memory, with original stack/loop balance and no pending
interrupts. It performs no audio fitting or reconstructed reference callbacks.

The initial promoted704 scenes include direct controller/value/allocation entries, current and
loaded program aliases, both descriptor-search directions and gaps, selected
and unselected dispatch, real allocation and existing circular records,
stationary/in-progress/equal-target retargeting, both code-word branches,
576 actual5231D ->54FA5 ->54F3C matching-program calls, and249 zero-code receiver
visits. Part channels in that MIDI cohort deliberately do not match; this
qualifies the global-program path separately from part/note dispatch.

Both final optimized and sanitized comparisons pass:

- 2112 retained visits and2214649536 exact checks, maximum error0.
- 76 new records,404 retargets,681 native receiver calls and360 controller-state
  messages; maximum50 ordered writes in one visit.
- 576 matching-program MIDI calls through the real router/fan-out.
- Actual519B2 store and50EEC global-word receivers. The latter's genuine initial
  NOP exercises the zero-code quantization branch, without patching reference
  code or using an observer cut.

Native contracts additionally check literal controller and nine-word record
contents, pending-RAM forwarding, real free-list accounting, equal-target
behavior, both quantization branches, actual store receivers, zero processing
allocations and early/late/downstream/capacity/missing-code/context/budget
rollback through the maintained Engine endpoint. The final native contracts
run with AddressSanitizer and UBSan as well as optimized compilation.

See the [scalar receipt](../validation/ti2-native-program-messages.json) for
hashes, scopes and cleanup. Early candidate runs are retained as narrower
cohorts: the first had controller-only native contracts, the second added record
contracts, the third added real MIDI fan-out, and the fourth added genuine
zero-code receivers. They are not substituted for final maintained-source
qualification.

Run `research/check_canonical_program_messages.py` with the supplied firmware,
original source/build and `--force-interpreter`, adding `--ubsan --asan` for the
sanitized variant. Use a fresh receipt path. DSP Lab removes every disposable
build, executable and firmware working image; private scalar/provenance and
promotion receipts remain local.

The final combined `make -j4 all test` gate passes all304 compiler targets
with stable source hashes. The actual MPC SDK native build/load/MIDI/state gate
also passes19 checks with no warnings or failures, a freshly generated18-page
skin and2,090 restored advertised parameters. Its re-saved state is byte-identical.
Owned SDK/native workspaces and the root build symlink are removed. These are
functional wrapper checks, not whole-TI2 audio or CPU qualification.

This is not complete general receiver qualification, full SR/interrupt/event
ownership, full-preset fidelity or desktop/ARM/device/CPU qualification. Normal
Classic/OSC3/source-cache and Hard/Tape Delay approximations, among other
retained-runtime work, still prevent a fallback-free engine.

The subsequent [key-scaling join](ti2-native-key-scale.md) preserves that cohort
and adds128 actual53319 receiver scenes. The current maintained checker runs
832 scenes; the original704-scene promotion receipt remains unchanged, with
the additional optimized/sanitized caller proof recorded by the key-scale
validation. This adds a qualified global receiver, not complete note streaming.
