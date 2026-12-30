# Agent011: fixed Character runtime boundaries

Actual identity `/root/agent011_character_admission`; baseline staged tree
`331356a25ee3dfb633be3ac22d61c2c6f4c28c20`. This composes the recovered
coefficient banks and original-word graph from Agents008/009. It does not claim
normal effects-bus admission or complete Character parity.

## Original runtime observations

The firmware does not execute every node at its loader-image address.
P57D81..P57D9E copies its runtime program into the generated program pool and
rewrites the descriptor's first X word. A first P5AF77 observation at its old
address captured no calls. Its unchanged golden audio is a negative diagnostic,
not evidence that Bass Enhancer bypasses its gain stage.

`comparison/ti2_character_runtime_probe.py` resolves the actual gain NOP as
`X[5AF59] + (5AF77 - 5AF5F)`. It uses DSP Lab's maintained capture mechanism,
one NOP site, original stock-JIT libraries and the existing Virion boot/render
adapter. Callback records are delayed observations, not instruction-retirement
timestamps or sample-accurate automation events.

At both 44.1 and 48 kHz the declared Character-Off arm captures two common gain
calls on DSP0. Bass Enhancer adds 1,536 calls on DSP0 whose target word exactly
matches the corresponding recovered private bank. DSP1 has no calls at this
site. Every captured context has:

| Coordinate | Value | Original consumer meaning |
|---|---:|---|
| Y20 | 6 | Gain shift |
| Y22 | 64 | Caller vector frame count |
| Y24 | 63 | Gain loop last index |
| Y26 | 31 | Paired filter loop count |
| Y27 | 0 | Contiguous source/destination vector offset |

The source note begins at frame65,536, releases at98,304, and render ends at
114,688 in256-frame host callbacks. The capture is installed at65,024. There
are no fitted gains, delays, curves, normalization or guessed clocks. At each
rate, untouched, repeated and observed renders have byte-identical complete
audio, exact initial/final512-byte controls, two original MMU mappings and zero
emulator faults. Calibration is freshly executed against the same golden
binary. This supports the observed original vector context; it does not prove
the caller's automatic graph-allocation epoch or every selector transition.

The existing dispatch P57DFB..P57E11 clamps a selector and jumps indirectly.
It contains no node construction or history initialization. P57E13..P57E2E
includes a second channel-dependent dispatch. Neither sequence establishes
that changing selectors resets, retains or reuses the graph. The Character
receiver's call through P541F6 schedules broader owner updates; its complete
allocation/rebuild consequences remain unqualified.

## Delivered API

`ti2_character_runtime.hpp` supplies `FixedRuntime`:

- `setResource(bank)` validates and copies a44.1/48k private bank. Invalid input
  preserves the owner. Replacing the current rate's bank explicitly invalidates
  its constructed graph; replacing the other rate leaves it intact.
- `prepare(rate)` and `reset()` explicitly discard graph state. These are native
  ownership boundaries, not a claim that each original parameter event resets.
- `construct(selector)` invokes the recovered original node-construction
  boundary with its bank. It rejects unsupported selectors, missing resources
  and mid-vector mutations without substituting another profile.
- `process(WordStereo)` streams original signed24 words in64-frame vectors with
  gain shift6. Caller partitions do not alter vector edges. Invalid samples do
  not consume a frame. Copying an owner preserves its complete continuation.
- `status()` distinguishes unsupported rate, missing resource, unconstructed
  graph and word-domain readiness. It does not report float-bus readiness.

Resource storage and processing allocate nothing. There is no firmware data,
coefficient payload, generic copied kernel, float conversion, sample-rate
conversion, new audio latency or implicit selector-reset policy in this owner.

`Effects::setTI2FixedCharacterResource(bank)` is the setup hook for the parent
Engine/resource wiring. `ti2FixedCharacterStatus()` distinguishes unselected,
unsupported rate, missing resource and `unqualifiedBoundary`. The final state
intentionally remains unqualified even with valid resources: this patch does
not silently install guessed float scaling or reuse archived Character curves
as the recovered implementation. Existing audio processing is unchanged.

## Validation and open gates

The native test exercises both rates and every fixed selector, vector-edge
partitioning, mid-vector copies, signed-word guards, resource replacement,
explicit construction/reset, status classification and zero processing
allocations. Optimized C++17/O2 and UBSan pass. The already qualified Agent009
original-instruction graph tests remain the arithmetic oracle; the new native
test checks ownership and composition, not new whole-chain audio parity.

OsTIrus's `dsp56kEmu/audio.h` specifies external I/O conversion:
`floor(clamp(float*2^23))` and `signextend24(word)*2^-23`.
That source does not establish how Virion's existing normalized *internal FX
bus* corresponds to the original internal bus. In particular, existing native
round-to-nearest bridges are not promoted as original ingress evidence. Normal
admission still requires that bus headroom/transfer, selector/program
allocation/reuse/reset/tails, and full-chain placement qualification. Parent
Engine/MPC setup, build registration, published DSP Lab pin, user documentation
and release qualification remain parent-owned. No commits, pushes, installs,
device access or restarts occur here.

Private receipts are in `private/ti2-completion-100/agent011/` in the campaign
worktree, including final44.1/48k controls, hashes, context counts, native checks
and failed setup/negative observation evidence. Firmware, extracted banks,
disassembly and raw audio are not published. DSP Lab workspaces remove reference
audio, readbacks, capture arrays, build products and native test binaries.
