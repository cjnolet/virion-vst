# Agent057: complete original colored-noise source component

Investigator `/root/agent057_colored_noise`, staged baseline tree
`8815ab7e1ea3509e96a285635626a5b72894049d`. Multi and external audio remain
excluded. This implements the original noise source bodies and explicit
canonical owners. It does not establish the automatic renderer, oscillator
FM6BC implementation, complete preset fidelity or MPC hardware performance.

## Implemented original paths

`ti2_noise_color.hpp` implements P4FE5B..7D, including the distinct low-pass and
high-pass branches, P503B0 interpolation and P503D0/P503EE vector processing.
The input color is an original positive signed24 Q16 coordinate. Exact midpoint
`400000` and adjacent fractional values retain their different original paths.
The supplied rate coordinate is the actual executing-DSP X484B7, rather than
native Hz, Y43 or a loader default. All source vectors retain their actual
64/128/256/512-word graph geometry.

Both filter branches reuse DSP Lab's maintained whole-sum floor first-order
kernel with the original scaling and coefficient signs. The low-pass entry
seeds its first output from the current second coefficient; it does not consume
the retained previous-output word at that entry. The high-pass entry consumes
the actual retained output. Both preserve the original input/output history
stores and coefficient/interpolation limiting boundaries. No generic pink-noise
filter, nearest resource-grid selection or floating replacement is used.

`ti2_shared_noise_owner.hpp` now composes the existing feedback core with the
complete colored callback, P4FE33 shared-buffer generation and P4FDF2 mixing.
Normal generation writes original X:C00, Split redirects it to X4C000, and
callback6BC reuses the existing shared bank without generating a second vector.
The exact white-color branch and zero-amount early return remain distinct.
Generated X and mixed Y words, the shared bank and expanded F/10 histories
publish together after validation. New full-path methods require explicit
`noise_color::Scratch` containing actual R4, Y4847A and Y4856E; temporary
half-vector changes restore exactly at the original wrapper boundaries.

The existing four-cell P922 initializer moves into the same shared owner.
`source_owner::randomizeFilterSeed` keeps its public signature as a delegating
wrapper. `shared_noise::Owner::randomizeFilterSeed` updates its actual first four
cells and Y46AC3 together. Phase-cache admission, LFO source publication,
feedback generation and filter initialization consequently have one available
canonical state owner, without an independent seed or random clock. The
backend still must call that owner at the real original dispatch phases.

## Raw controls and resources

`ti2_noise_control_owner.hpp` implements authenticated raw37 Amount and raw39
Color receivers directly on the caller's canonical `PartSnapshot`, including
all positive24-bit fractional coordinates and actual Y4847A publication. P238's
parallel `MOVE A,B` limits the completed lookup before its subsequent shifts;
preserving the lookup accumulator through that move causes a one-word error.
The existing P233 Channel/Patch Volume law remains unchanged.

`research/extract_noise_color.py` authenticates the firmware and instruction/
receiver anchors, then emits private shape, interleaved filter and amount curves
plus the existing private receiver metadata format. `noise_color::Resources`
parses the exact versioned payload, rejecting damaged headers, truncated or
trailing data. Loading belongs to setup; processing and receiver updates
allocate nothing. Firmware, extracted tables, snapshots and audio are excluded
from maintained source and patches.

## Qualification

The historical `comparison/reference/noise_color_check.cpp` remains byte-for-byte
unchanged. The new original oracle is `noise_color_owner_check.cpp`.
The maintained reproduction is `research/check_noise_color.py` with
`--firmware`, `--original-source`, `--original-build`, `--rate-context` and
`--output`. Use the pinned DSP Lab69f0dfb environment. The rate-context directory
contains the qualified `context-44100.json` and `context-48000.json` captures:
each has actual live observations from both cores, two genuine MMU mappings,
zero faults and positive finite audio. Only their hashes and scope are public.
These are explicit observed coefficient contexts, not rate-producer or live
sample-rate transition qualification.

Final O2 and UBSan original checks each pass with zero word error:

- 16,384 complete coefficient/filter vectors, including both branches and
  arbitrary valid incoming histories.
- 524,288 independent coefficient prefixes: every low16 fraction in four
  declared ranges around zero, the midpoint and the upper endpoint, at both
  actual rate coordinates.
- 32,768 persistent complete visits covering shared generation, external
  colored generation, normal mixing, Split,6BC reuse, zero amount and P922.
  All512 shared cells, full X/Y vectors, histories, phase publication and
  interpolation/half-vector scratch are compared after every visit.
- 131,072 independent amount-law cases, plus147,456 canonical receiver visits
  comparing every part word and scratch publication. Both receivers cover all
  128 authored values and every high fractional word `7F0000..7FFFFF`.

The new colored/source checks compare56,197,120 words and the canonical receiver
checks106,610,688 words per optimization: **162,807,808 new exact words**.
The preserved root white/shared-noise oracle independently compares21,527,744
more words per optimization. Every original test has a genuine MMU mapping and
no diagnostic faults. Native O2/UBSan checks cover parser bounds, source/context
rollback, LP/HP state distinctions, canonical receiver and P922 adapters, legacy
white/phase/source-owner behavior and2,048 allocation-tracked full transactions
with zero allocations. The public scalar receipt is
[agent057 validation](../../validation/ti2-completion-100-agent057.json).

An invalid stage-only fixture omitted Y4856E and produced an invalid original
DO count; no processor conclusion was taken from that run. Its bulk diagnostics
were removed after retaining concise failure evidence, hashes and the recipe.
The valid original P23D transfer counterexample and all corrected runs are
retained privately. DSP Lab workspaces removed every generated binary, seed and
resource after each run. Owned raw disassembly images were removed after saving
reproducible extraction/inspection recipes. No commit, push, install, device
operation or host restart occurred.
