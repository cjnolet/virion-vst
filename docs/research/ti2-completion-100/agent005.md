# Agent005: exact fixed-Character filter kernels

Actual identity: `/root/agent005_character_kernels`. Consumer baseline is
staged snapshot tree `0370fdf4c12491fdfed92e0b7d35c8bc200482c9` above main
`86c8168`. Shared source starts at DSP Lab `7fdcc3e` in an isolated checkout.
No original firmware bytes, coefficient tables, disassembly or audio are shipped.

## Implemented arithmetic

`ti2_character_kernels.hpp` composes the shared fixed-filter primitives and
owns the recovered TI2 schedule:

- Original first-order consumer `P59525` reuses the existing nearest-even
  signed24/Q22 three-product primitive unchanged.
- Ordinary biquad `P596A1` reuses the existing nearest-even signed24/Q22
  five-product primitive unchanged.
- Scaled biquad `P59725` scales the complete feedforward sum by32 before its
  unscaled added-feedback terms. First/last vector samples round nearest-even;
  interior samples floor. All returned words saturate to signed24.
- The scaled descriptor's six persistent words contain `input2`, preceding
  `b2`, `input1`, preceding `b1`, `output2`, `output1`. First-sample `b1/b2`
  and second-sample `b2` come from that preceding coefficient history. Later
  samples use current coefficients. Current `b1/b2` are committed at vector end.

The original interior ASR5/ASL5 pair discards bits below the final floor
transfer; it does not justify per-product rounding or a float substitution.
The vector is even and at least two samples; callers preserve its index across
host callback splits and keep its coefficient set immutable. There is no
buffering, lookahead, float conversion, allocation or additional latency.
Explicit reset clears all six history words. Coefficient generation, graph
initialization and control/update clocks remain caller-owned requirements.

The generic addition belongs to DSP Lab's `runtime_fixed_filters.hpp`:

```cpp
fixedSecondOrder24Q22ShiftedFeedforward<LeftShift, FixedFilterRounding::nearestEven>(input, coefficients, state);
fixedSecondOrder24Q22ShiftedFeedforward<LeftShift, FixedFilterRounding::floor>(input, coefficients, state);
```

It accepts compile-time shifts0..12, adds the unscaled feedback products, and
uses the existing portable exact transfers. Signed64 bounds are documented.
Existing shared entry points, arithmetic and defaults are unchanged. The DSP
change has its own tests, runtime API documentation, CMake target and runnable
example. Virion has no local copy of the generic recurrence.

## Original instruction evidence

`comparison/reference/character_kernels_check.cpp` executes the caller-supplied
TI2 OS5.1.7 original programs in the OsTIrus/Gearmulator DSP interpreter and
compares every output/history word with the native adapter. Original source and
library hashes are retained privately. The accepted run initialized emulator
MMU-backed memory outside the restricted sandbox. It is a component instruction
checker, not a whole-patch audio render or a physical hardware capture.

All12288 blocks pass:4096 per kernel,525804 output words and49152 final history
words, with maximum error0. Cases include32 coefficient endpoint combinations,
128 directed product/tie cases and seeded arbitrary signed24 states/coefficient
sets per kernel, vector sizes2/4/16/64/128, offsets0..6 and in-place processing.
Saturation and arbitrary preceding coefficient words are checked explicitly.

An initial harness fixture incorrectly placed first-order feedback atY37.
The original modulo-three bank isY38/Y39/Y3A; correcting that fixture resolves
the mismatch without changing expected outputs, arithmetic or thresholds. The
failed diagnostic is retained. The first sandboxed unit run used the emulator's
memory fallback; the accepted rerun has successful MMU initialization instead.

Independent DSP Lab exact-rational tests exercise34448 rows per build across
O2/O3, UBSan and the portable-fallback recipe: both rounding policies, shifts
0/1/5/12, all1024 operand extrema per policy/shift, tap ties, cancellation,
saturation and interleaved coefficient/reset/channel histories. Virion tests
also check vector boundaries, retained coefficients, callback splits, repeated
reset, zero input and no render allocations. Wheel/sdist, installed-wheel and
CMake checks are recorded in the scalar receipt.

## Integration boundary

These kernels are implemented and original-word validated. This task does not
enable Character audio processing or close fixed-profile coefficient generation,
private resource parsing, graph initialization, native float ingress, bus order,
lifecycle, complete sound parity or device CPU gates. Agent002's separate32
fresh full-firmware audio controls establish the fixed topology/control behavior;
they are not rerun or represented as this kernel checker's own audio captures.
The shared DSP Lab source change still requires the coordinator's commit,
publication, immutable-pin installation and combined consumer qualification.

Owned temporary binary/audio/install/CMake workspaces are removed after checks.
Maintained source, concise private scalar/hash/failure receipts and the extracted
original recipe from Agent002 remain. No commits, pushes, plugin installations,
shared-library mutations or host/device restarts are performed by Agent005.

## Final package and suite checks

The full DSP Lab suite passes166tests with6documented optional skips. Wheel and
sdist builds, installation of that wheel into an isolated target, native use of
its packaged header, and CMake build/test/install checks pass. Both native O2
and UBSan adapter checks pass. The initial CMake executable was absent from PATH;
using the already installed build-environment CMake/CTest fixes that setup issue.
No failed test threshold or source expectation is changed.

The [scalar receipt](../../validation/ti2-completion-100-agent005.json) records
source/input/binary/library hashes and separate package/consumer gates. In
particular, explicit `reset()` to six zero words is an API operation; the
original graph's allocation/cache initialization, reuse and lifecycle remain
separate unknowns. The node initialization routine's zero stores do not prove
that every warm or reused original graph restarts those histories.
