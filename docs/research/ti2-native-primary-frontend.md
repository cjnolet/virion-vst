# Canonical TI2 primary-source preparation

The later [source pipeline checkpoint](ti2-native-source-pipeline.md) adds cached
source replay, a word-only source kernel and the atomic
`Engine::renderTI2CanonicalPrimarySource` composition. It also corrects the
shared-noise X:E/X:F/Y:F publications exposed by the joined reference check.
The figures below describe the earlier preparation checkpoint; current checker
receipts include the additional canonical vector comparisons.

`ti2_canonical_primary_frontend.hpp` connects the recovered P72F primary-control
frontend to the canonical RAM transaction used by envelope/LFO/matrix production.
It prepares the live pitch, shape, mix, coupling and source descriptor state
needed by the next P430 source vector. This is native processing; firmware
execution is used only by the private reference checker.

The bridge reads the actual part and physical identities, part controls,
physical histories, seven Y7..YD source words, B1C..B27 caches, shared globals,
advanced descriptors and current timing/rate inputs. It calls the existing
`primary_control::prepare` algorithm, then stages its physical, cache, global
and scratch updates in the same pending journal. Reads see preceding writes.
Missing words, invalid addresses, unsupported frontend contexts or journal
capacity failures preserve both the input transaction and result for retry.
No normalized Engine controls or replacement samples fill absent memory.

Internal-noise FM (callback 6BC) uses the actual 512-cell shared-noise buffer,
expanded voice, current color/curve/volume resources and interpolation timing.
An ephemeral native noise owner processes that state. Changed shared cells,
expanded state and interpolation/half-frame scratch are published atomically
with source preparation. Processing allocates no heap memory.

## Engine composition

`Engine::serviceTI2CanonicalPrimaryFrontend` exposes this frontend through the
existing canonical source-initialization binding. It adds no resource bank to
Engine. The existing current 48 kHz setup and lifecycle guard applies; an
unbound Engine returns `unprepared`.

`Engine::prepareTI2CanonicalPrimarySource` joins the complete envelope/LFO/matrix
control producer and this frontend in one outer transaction. Its result contains
the produced source words and the actual `primary_control::Result`, including
the source visit profile. A late frontend failure rolls back the preceding
control-production changes as well. The caller supplies current canonical RAM,
register/addressing inputs, timing and the ordinary/alternate source code epoch.

The frontend does not execute source vectors or publish firmware P-code patches.
It does not return firmware volatile registers. Existing native source kernels
remain responsible for vector execution. Unsupported advanced models, tuning
and addressing contexts reject through the existing frontend contract.

## Qualification

The reference checker uses firmware SHA-256
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a` and seed
470047. It runs the new frontend before the original P72F execution, compares
its pending writes at the original P430 boundary, then compares the existing
native source kernel with the original continued source vector. Candidate
noise input for that vector comes from the pre-frontend noise cells plus the
candidate journal, rather than substituting post-frontend reference cells.

Optimized and UBSan builds each passed 4,096 visits and 3,396,529 exact
word checks with maximum error zero. The authored cohort covers all 55 physical
identities, 64/128/256/512-frame vectors, current primary waveform descriptors,
685/6A0/6AA/6BC coupling, alternating ring coupling and four noise colors.
Four visits per fixture retain native physical/cache/global source state while
authored controls change. The shared noise bank is seeded from the reference
at each pre-visit boundary; this is not an independent continuous whole-engine
memory-bank comparison. This new bridge cohort qualifies the ordinary code
epoch; alternate execution needs separate qualification.

Native tests cover direct and Engine endpoint agreement, the atomic joined
control/frontend call, first/middle/last missing reads, exact retry journals,
capacity, result rollback and zero allocations. A missing shared-noise input
after successful control production verifies rollback across the join.

The default-render preservation probe against `8663a95` passed with all
15,360,480 output bytes identical across its five-rate/four-block cohort,
including control edits, release, panic and both procedural FX modes. This
confirms same-platform compatibility; it does not establish TI2 audio parity.

The final `make -j6 all test` gate passed with 203 compiler invocations and
unchanged source hashes during the run. It includes the new native test and
existing Engine audio/lifecycle/allocation, canonical DSP, preset/import, CLI
and extraction checks. The retained gate receipt confirms removal of the
temporary build symlink and DSP Lab workspace.

Reproduce with the repository's pinned DSP Lab environment:

```sh
python research/check_canonical_primary_frontend.py \
  --firmware /path/to/local/TI2.bin \
  --original-source /path/to/local/gearmulator \
  --original-build /path/to/local/reference-build \
  --output /path/to/fresh/private-receipt.json
```

Repeat with `--ubsan` and a fresh receipt. Genuine MMU mapping and clean
reference diagnostics are required. Receipts under `private/voice-controls/`
retain hashes, commands, dependency identity, results and workspace cleanup.
Seeds and compiler products are removed by DSP Lab workspaces. Static
inspection retains hashes/ranges and findings; raw disassembly is removed.

## Remaining production work

Ordinary `Engine::render` still uses approximation paths. These canonical
endpoints do not yet implement the complete startup/program construction,
note/physical allocation, source-cache restoration, source/vector production,
quality/Unison and graph scheduling, retained audio-chain lifecycle or MAIN FX
sequence used by normal streaming. Firmware agreement at this preparation
boundary does not establish complete preset parity or remove those fallbacks.
