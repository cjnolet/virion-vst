# Native TI2 joined voice chain

`ti2_canonical_voice_chain.hpp` executes the recovered first-pass and
additional-pass voice segments as one native transaction. The new
`Entry::preparedSource` begins before excitation/noise and joins their real
processing and first-vector setup into the same transaction. It joins voice
drive, Filter 1, saturation, Filter 2 and vector output, including Split and
the Moog dispatch already implemented by their component kernels. Register
restoration, scratch, histories, writes and external-memory aliases propagate
between stages in original execution order.

The nonzero PART+93 route executes the original paired Y-to-X vector copy and
rejoins output mixing. It does not substitute silence or bypass output.
No firmware instructions execute in this native implementation.

The caller supplies canonical memory, original registers, the pending journal
and the pinned DSP Lab address policy. Missing words, unsupported dispatches,
invalid address/count and journal exhaustion preserve the complete input
transaction. This does not initialize an absent canonical image. There are no
allocations in processing.

## Reference qualification

The reference runs the original uncut first-pass or additional-pass segment
through its real control-flow exits. It does not intercept calls to the joined
DSP components. The fixture authors the existing Moog self-modified output
sites as in the component reference checks. The comparison stops independently
at the set of real exits and checks that the native continuation agrees.

The initial implementation qualified 2,048 downstream-only scenarios. The
extended optimized and undefined-behavior-sanitized runs each passed:

- 3,072 scenarios, RNG seed 100006.
- 14,759,880 exact tracked-memory and register checks, maximum error zero.
- 64/128 frame vectors, all 55 physical identities, internal/external parts.
- Classic/Moog filtering, Split, twelve saturation dispatches, nonzero PART+93
  routing, pending aliases and both later-pass/finished continuations.
- Native allocation, first/middle/last read failure, retry, journal capacity
  rollback and exact routing-copy checks.

Reproduce from the repository root with the Python interpreter containing
`requirements-dsp-lab.txt`:

```sh
python research/check_canonical_voice_chain.py \
  --firmware /path/to/local/TI2.bin \
  --original-source /path/to/local/gearmulator \
  --original-build /path/to/local/reference-build \
  --output /path/to/fresh/private-receipt.json
```

Repeat with `--ubsan` and a fresh receipt. Reference memory mapping must succeed;
reference diagnostics, stderr or a mapping fallback invalidate the run.
Firmware SHA-256 is
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
Each receipt records the source, firmware, seed and library hashes, dependency
installation, exact commands and cleanup. Compiler products and extracted seed
files use DSP Lab workspaces and are removed on success or failure. Private
receipts for this implementation live in `private/native-audio-graph/`.

The complete native `make -j6 all test` gate also passed against the final
source hashes (200 compiler invocations), including engine audio/lifecycle/
allocation tests, canonical completion tests, CLI and effect extraction tests.
An earlier `-j4` run reached its 600-second time limit during behavioral
testing; it remains an incomplete run, not a pass. The final run used an
1,800-second limit. Both runs cleaned their DSP Lab workspaces.

## Remaining integration

This is a recovered DSP composition boundary, not activation of a complete
TI2 renderer. Ordinary Engine playback still uses existing approximations.
The executing caller must prepare the real oscillator/control vector,
continue additional-pass scheduling and publish the transaction into
the canonical graph. The returned continuation is an actual executing boundary;
it is not a successful claim that its body ran. Excitation/noise and first-vector setup now execute inside the new
prepared-source entry. The four recovered vector scheduling routines are also
available separately; this does not supply the remaining envelope/control
services called between voice passes. MAIN effects, startup and
program/held-note graph lifecycle also require their own native integration.
Full-preset sound parity and removal of **all** engine fallbacks remain open.
