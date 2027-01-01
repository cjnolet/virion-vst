# Explicit distortion ownership

Effects no longer contains the unreachable generic normalized-tanh transfer or
its Drive/normalization cache. Sanitized nonzero selectors are fully partitioned
between the native graph owners and the explicitly configured remaining Hard4
processor. Missing native resources reject at admission before processing;
they cannot reach another transfer. Ordinary and expanded orchestration now
call those owners directly.

| Selectors | Owner |
| --- | --- |
|0|Off|
|1–3|Native primary graph|
|4|Remaining Hard approximation|
|5/7|Native Digital/Rectifier|
|6|Native Wave Shaper|
|8–11|Native old reducers/filters|
|12–17|Native common distortion|
|18/19|Native modern reducers|
|20–25|Native spice graphs|

This removes dead code after the [Light replacement](ti2-native-light-playback.md).
It does not replace Hard, delete supported features, change resource errors or
establish engine-wide fallback completion. The standalone portable Hard transfer
also remains. Canonical startup, live program/voice memory, shared heap/clock
and complete ordinary scheduling remain required for the wider request.

The [scalar receipt](../validation/ti2-distortion-routing-ownership.json) records
exact preservation against unsigned commit598d4fdf. DSP Lab compares4160 cases
under O2 and O3: every selector, five rates, ordinary/expanded, authored/imported,
research/production, missing/present synthetic resources, bypass, Drive/Mix/
matrix edits, reset and tails. Each variant emits17405444 identical bytes,
including stereo doubles and wet-work counters. Synthetic resources exercise
routing; these are compatibility checks, not new firmware-fidelity claims.

A fresh native all/test gate passes251 compiler invocations and all tests.
A fresh actual native SDK build passes19 host checks with zero warnings or
failures, restores2084 parameters and re-saves byte-identical state. Runtime
source hashes match the preservation, native and SDK snapshots. All completed
owned workspaces are removed; no audio, binaries or private tables are committed.

## Current-main integration

The same removal is requalified against current-main51106617 and its pinned
DSP Lab a5805e7b7645f9d62a6ecd4030991bab52bf9edf. O2 and O3 each preserve
all4160 routing cases and17405444 output bytes exactly. A fresh full native
build compiles292 targets and passes every test. The actual SDK build, with the
retained private DSP resources and newly generated18-page skin/profile, passes
all19 host checks with0 warnings/failures, restores2090 exposed parameters from
6522 internal values and saves byte-identical state. This is compatibility and
wrapper evidence, not original full-preset fidelity or device performance.

The initial temporary SDK layout error, unpackaged resource/profile failure,
and missing packaged-skin staging attempt remain retained. The passing run uses
the proper repository layout, authenticated resource cohort and generated compact
profile; no assertion or acceptance threshold was relaxed. All disposable run
workspaces, binaries and renders are removed. See the
[current-main receipt](../validation/ti2-distortion-routing-current-main.json).

The independent cache checkpointf3ed45c is preserved on its local checkpoint
branch. Main already contains a newer overlapping native owner composition,
which this integration preserves. Neither that checkpoint nor this dead-route
removal completes the engine-wide request: Hard4, Tape Delay, complete ordinary
canonical scheduling and end-to-end qualification remain open.
