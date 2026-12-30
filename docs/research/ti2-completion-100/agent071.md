# Investigator071: reducer/filter distortion family

Implemented original table56B39/raw228 selectors8–11 and18–19 through the
explicit word-output path, using their actual outer body56BD5. The programs
are Old Bit Reducer, Old Rate Reducer, Low Pass, High Pass, Rate Reducer and
Bit Reducer. This body performs the original dry/wet gain split around the
selected inner processor; it has no classic-body treble/highcut stages.

`ti2_distortion_rate_word.hpp` recovers the four legacy programs and the two
modern programs, their exact control producers, reciprocal quantization,
sample timing, first-order filters, fractional tables, exponent shifts and
DMAC transfer. `ti2_distortion_rate_graph.hpp` retains the actual graph gain,
cooldown and modern-rate histories. Its typed adapter runs after Filter Bank
and before HP, stages changes and commits only after POSTMIX. It adds no
allocation, float bridge, sample buffering or latency. Engine, effects,
Makefile and schema are unchanged.

The actual56C52 wrapper sets M6=$3F and N6=2 before506DE. Qualification executes
that wrapper, preserving the distinction between graph selection and the
actual legacy record. Graph tests deliberately use different legacy programs
and real null owners. The extended old-rate phase persists through all64
samples and limits only when stored; the held output precedes a new latch.
Old Bit Reducer's flagged prescale consumes the actual unity control word.
Short immediates retain their signed placement, including Bit Reducer's
negative half-scale midpoint. The filter producer clamps its coordinate
before adding the rate offset.

Legacy PART X35/Y35/X36/Y36 remain in the canonical `SingleOutputOwner` added
by070. A stateful direct graph visit requires its actual snapshot. Construction
never resets that owner, and no graph's returned snapshot is authoritative.
Runtime tests interleave two independently retained graphs against one owner,
with exact canonical-state comparisons. Modern Rate Reducer's separate three
words per channel remain with its graph. Snapshots, output and all histories
roll back together after a later failure.

## Qualification

[Scalar validation](../../validation/ti2-completion-100-agent071.json) links the
private reproducible receipts. O2 and O2+UBSan use published DSP Lab
034a2c5e5a0253810a9564d0ea55ba8e38944d13, version1.2.0.dev6. Original execution
uses genuine MMU mapping, zero emulator faults and empty stderr. No fitted
alignment or gain is used; the acceptance threshold is exact word equality.

Each build compares:

- 4,096 actual-wrapper contexts:524,288 audio words,16,384 PART words and4,096
  control words, including arbitrary signed inputs/history and both legacy
  rate-scale/offset contexts.
- 4,096 contexts for each modern kernel:524,288 audio and12,288 retained words,
  including silence, negative inputs, zero increment and the full-rate branch.
- 32,768 modern producer contexts:65,536 control words, both original rates,
  fractional controls and16,384 high-fraction contexts.
- 6,144 continued full-graph vectors across all six selectors:786,432 audio
  and49,122 state words, with cross-selected legacy owners, null owners,
  cooldown, Mix0, full wet, signed controls and in-place modern processing.

Maximum compared error is0. Native synthetic tests run without private files;
the explicit original-resource mode also checks malformed resource rejection.
Both cover literal plan admission, before-HP composition, unavailable canonical
history, graph copies, failed POSTMIX/retry, dormant-prefix state, interleaved
retained graphs and zero render allocations. Affected common/classic distortion,
word-output, Analog Boost, Cabinet and Widener regressions pass in both builds.
The existing common test now expects selector8 to require its newly supported
resource, and recognizes the newly admitted plan family.

## Reproduction and limits

Use `research/extract_distortion_rate_word.py` and
`research/check_distortion_rate_word.py`; the checker accepts the campaign's
firmware/source/build arguments, a fresh output receipt and optional `--ubsan`.
Resources use authenticated populated coefficient words only. Every table entry
is required; no loader hole or mutable word is replaced by zero. The caller owns
the actual resource epoch and explicit control words. No automatic live receiver
scheduling, resource-epoch publication, full-preset/host/device or CPU acceptance
is claimed. Spice20–25 and the distinct postWatch family are separate work.

Private receipts, reproduction recipes and failed hypotheses are retained in
`private/ti2-completion-100/agent071/`. Generated binaries, seeds, resource
payloads and owned temporary workspaces were removed. Interrupted cleanup was
verified and recorded. The patch preserves unrelated068 Classic Delay files.
No commit, push or installation was performed.

Original assigned baseline:2da3f20cf04ba751a39d0bfe8ae223c656f76e13.
Updated staged baseline:2e346e6070394604ee9938f96251c824ba9a78a8, containing070's
canonical owner and the published dependency. Shared deltas were preserved and
verified against that baseline before export.
