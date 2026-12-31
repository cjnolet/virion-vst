# Native excitation, shared noise and vector scheduling

`ti2_canonical_voice_noise.hpp` implements the TI2's executing excitation,
white/colored noise mixing, shared-noise generation and vector geometry/offset
routines. It works directly on canonical registers and a provisional word
journal, preserving external X/Y aliases, shared noise-bank state, accumulator
fractions, prefetch order, address modifiers and expanded voice histories.
It introduces no independent RNG seed, analytic color filter, gain fitting or normalized
float conversion.

The excitation path preserves its shared sign history, negative-slope
initialization, decaying accumulator and terminal threshold. White noise and
colored noise share the original feedback recurrence and canonical noise bank.
Colored mixing preserves the Split in-place branch and the source callback's
shared-buffer reuse branch. Lowpass and highpass coloring use the recovered
coefficient lookup and paired filter pipeline, including the distinct lowpass
history initialization. The existing saturation filter shares that paired body;
its downstream voice-chain comparisons remain exact after this extraction.

The first source-preparation entry in `ti2_canonical_voice_chain.hpp` now
executes excitation, noise mixing and first-vector setup before the previously
recovered drive/filter/saturation/filter/output sequence. One transaction covers
the entire segment; a late failure publishes no upstream noise, excitation,
filter, ring, register or scheduling changes.

The standalone scheduling entries consume the current DSP clock, quality,
frame-count, unity and offset words. They preserve the firmware's quality clamp
and derived geometry, source modifier, additional-pass count, next offset and
address updates. Configure admits exponents 0 through 31; unsupported geometry
is rejected transactionally. No host-rate or UI value fills a missing clock word.
Reference callers enter with SR=0. Flags and stack state are outside the
documented component register interface; arbitrary incoming DSP scaling modes
are not qualified by this component.

## Validation

Firmware SHA-256:
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
The reference executes untouched routine bodies, using only a normal call/return
sentinel for the standalone calls. The joined comparison executes the uncut
source-preparation-through-output segment and stops at its actual continuations.
Reference MMU mapping must succeed; mapping fallbacks or diagnostics fail the run.

Optimized and undefined-behavior-sanitized builds each passed these separate
cohorts without normalization, fitted alignment or arithmetic tolerance:

| Cohort | Scenarios | Exact checks | Maximum error |
| --- | ---: | ---: | ---: |
| Excitation, noise and four scheduling entries | 3,584 | 3,530,948 | 0 |
| Joined source preparation and voice chain | 3,072 | 14,759,880 | 0 |

The standalone cohort uses RNG seed 100009, 64/128/256/512-frame vectors,
internal/external part addresses, all 55 expanded identities, random signed
noise/history/source words, white/lowpass/highpass colors, zero amount,
shared-source reuse, Split, excitation terminal/signed endpoints, modulo/linear
addressing and varied quality clamps. Checks cover tracked words and all
represented R/M/N, X/Y data and A/B accumulator registers. These are authored
word-level fixtures, not full presets or measured audio parity.

Native checks cover allocation-free execution, failed first/middle/last reads,
capacity, exact rollback/retry, unsupported entries and invalid quality. The
zero-filled bank policy is explicitly synthetic and is not used by production
canonical readers.

Reproduce with the pinned DSP Lab Python environment:

```sh
python research/check_canonical_voice_noise.py \
  --firmware /path/to/local/TI2.bin \
  --original-source /path/to/local/gearmulator \
  --original-build /path/to/local/reference-build \
  --output /path/to/fresh/private-receipt.json
```

Repeat with `--ubsan` and a fresh receipt. Use
`research/check_canonical_voice_chain.py` with the same arguments for the joined
cohort. Private receipts in `private/native-audio-graph/` retain source/firmware/
library/input hashes, dependency identity, commands, results and cleanup status.
DSP Lab workspaces own disposable binaries and extracted seed files. Static
inspection hashes and reproduction ranges remain after raw disassembly cleanup.

The full `make -j6 all test` gate passed against the final source hashes
(200 compiler invocations), including canonical completion, ordinary engine
audio/lifecycle/allocation, preset/import, CLI and extraction checks. Its
private receipt also confirms temporary build workspace cleanup.

## Playback integration remains open

Normal Engine playback still uses its existing noise RNG and analytic color
path. These recovered routines are now composed in the native canonical voice
chain; they are not silently attached to an incompatible scalar float bus.
Activation still requires the executing oscillator/control producers, per-pass
control services and retained graph lifecycle. MAIN effects and complete native
startup/program construction also remain integration work. No complete
all-fallback-removal, full-preset, VST/MPC host or hardware parity claim follows
from these finite reference cohorts.
