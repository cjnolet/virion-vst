# TI2 capability integration with current main

This integrates capability checkpoint `a1902d5` with public main
`e4107c1e4b4abb8004ff56f1d5c564871094c1e0`. Full TI2 Single-mode support remains
unfinished; Multi mode/part routing and external-audio-dependent features remain
outside the requested target. See the [capability work](ti2-capability-completion.md)
for implemented features and remaining work.

The merge retains the searchable, multi-category preset browser, transient plot
state policy, measured LFO3 rate, and Room Send/Split panning corrections already
on main. It adds the legacy program upgrade view, canonical input-preset
classification, independent Unison LFO phase, and extended regression coverage.
Shared recovered velocity/initial-phase code and historical validation records
are retained without duplicating controls or dropping the later display receipt.

## Stable parameters

All 5,838 existing public-main parameter IDs keep their indices. The new native
Unison LFO Phase field appends at index 5,838, followed by four dropdown UI fields.
The resulting schema has 5,843 internal parameters, 520 native fields and 202
editable parameters. The browser's indices 5,830–5,837 are unchanged. The earlier
unreleased checkpoint's index 5,830 is historical and is not reused over a
published browser parameter. Project chunks identify controls by their stable
names. The generated skin and adapter use the regenerated indices.

## Validation

Combined-source results and source hashes are recorded in the integration
[scalar receipt](../validation/ti2-capability-main-integration.json). Native tests,
adapter/feature-state tests, browser tests, skin and panel checks, corpus
mapping/state checks and the real worker suite pass on this combined source.
The native library compiles and renders finite, unclipped audio. The generic
SDK host state check remains failed: the full view reports 60 transient plot
readback differences while re-saving an identical chunk; the grouped view
reports the search-keyboard open flag resetting. These are retained failures,
not a passing release gate. The grouped schema has 2,054 published slots. Historical checkpoint reports
continue to describe their original source and cohorts. Functional coverage
and exact TI2 sound/timing equivalence remain separate claims.

The nine catalogue tests require `MPC_PLUGIN_SDK`; their initial invocation
omitted that environment variable. The corrected invocation passes all nine,
with the initial setup error retained. The strict corpus activation gate remains
a separate completion gate and must not be reported as passing while required
Character, Phaser or Filter Bank processing is absent.

The prior unpaced asynchronous SDK-host state failure remains retained as an
open qualification issue. The documented synchronous offline-host mode and
real worker fixtures are separate validation cohorts. Neither establishes MPC
hardware performance. No plugin installation or device restart is authorized
by this source merge.
