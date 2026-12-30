# Agent008: original fixed Character coefficient resources

Actual investigator: `/root/agent008_character_coefficients`. This delivery is
relative to staged baseline tree `a836afed1eb8697cdb7944f0a6bd7d4fdec7f630`
over main `86c8168`. It implements coefficient extraction and a bounded native
resource adapter for fixed Character selectors 1, 2, 4, 5 and 6. Original TI2
firmware and OsTIrus/Gearmulator execute the coefficient generators offline.
There is no analytic substitute, fitted curve, fallback EQ or embedded original
table. Firmware, generated banks and contextual words remain private and ignored.

## Recovered generation

`research/extract_character_coefficients.py` composes the existing authenticated
loader and fixed-graph extractors with a minimal read-only original device
context. `comparison/reference/character_coefficient_context.cpp` boots an
original TI2 device, explicitly notifies its sample rate, renders one second,
and observes both DSPs on their DSP threads. Both agree on the rate word and
the two fixed control inputs. The accepted 44.1 and 48 kHz runs have two MMU
mappings and zero emulator faults; rates outside this measured cohort are rejected.
The observed rate words must equal the corresponding authenticated firmware
rate-table rows. Firmware hashes must agree between context and extraction.

The recovered original node arguments drive `character_coefficients_capture.cpp`:
curve coordinate helper P5AAAD, biquad generator P595BD and first-order generator
P594A8. Their original completion routines run to the explicit stop target;
helper executions are bounded to 2000 interpreter instructions. The actual node
sequence yields 10 curve results, 11 biquads, 2 first-order stages and selector6's
original target gain word. All expected curve/stage results are required exactly
once, with topology, widths and value ranges checked before writing the resource.
Static original inputs retain loader addresses; encoded temporary pointers alias
by their original low19-bit identity and are assigned separate scratch cells.

Fresh extraction was repeated after tightening curve/gain validation and removing
an unused scratch-table observation. Both resource hashes remain unchanged.
These words are produced directly by original instructions. This is not a claim
that an independently implemented native coefficient generator was differential
checked: no such replacement generator is part of this delivery.

## Native resource contract

`include/virion/ti2_character_coefficients.hpp` provides `FixedCoefficientBank`,
`FixedProfileCoefficients`, `parse()` and `loadFixedCoefficients(std::istream&)`.
A bank is exactly 272 bytes: eight LEu32 header words followed by 80 signed24
little-endian words. The header identifies magic, version, sample rate, original
rate word, five profiles, three stage rows, five words per row and zero flags.
Profile order is 1, 2, 4, 5, 6. Each profile stores three rows then its gain word.
Rows preserve original Y38..Y3C order; first-order rows have two canonical zero
trailing slots, and inactive rows and non-selector6 gains must be zero.

Parsing is bounded and rejects missing/trailing bytes, unsupported rate/header,
nonpositive or out-of-range rate words, malformed signed24 fields, zero active
rows and noncanonical unused fields. Lookup returns null for every unsupported
selector; no other profile is substituted. Stream loading belongs on the setup
thread. It allocates no dynamic resource and never returns a partial bank.
The gain word is the original target, not a normalized stateless multiplier;
Agent009 owns its history-dependent vector consumer and graph lifecycle.

## Validation and qualifications

O2 and UBSan builds pass synthetic malformed-resource/lookup/stream checks and
load both actual original-generated banks. Five Python test methods exercise
context/rate/MMU checks, distinct DSP identity, completeness/duplicates, curve
coverage, topology, coefficient/gain bounds and temporary-pointer aliasing.
The [scalar receipt](../../validation/ti2-completion-100-agent008.json) retains
hashes, commands, outcomes and cleanup status without original resource words.

Agent009 independently reports exact wholegraph original-kernel output/history
matches with these actual banks at both rates; that result belongs to its own
receipt. This adapter alone does not establish float ingress/egress, engine bus
order, allocation/cache initialization, full-patch sound parity, host/device CPU
qualification or Character selectors outside this fixed subset. There is no
silent sample-rate conversion or extrapolation for other rates.

Two failed interpretations are retained privately: D1A is an offset within the
existing frequency-table address, not an absolute generated Y:D1A table; and the
original rate-table row stride is four words, not five. Neither was resolved by
normalizing observed data or relaxing a threshold. The final context observer
no longer captures the irrelevant Y:D1A scratch region.

All temporary executable/object/seed/plan workspaces were removed through DSP
Lab's workspace context manager. Private banks, concise logs and reproducible
build/generation recipes remain for coordinator integration. No commits, pushes,
installs, restarts or shared Engine/Patch/UI/schema/pin changes were performed.
