# EDM256 integration with current main

The user requested main integration after reviewing the completed campaign.
The integration base is `2c9e2aa81c6dabd8e1e9556d9ea068f5983fce97`.
The original campaign remains frozen at
`9671570957e871390c7636976e4809abb3c6ec75`; its measurements and limitations
in [the campaign report](edm-parity-256.md) are historical evidence.

The 24-file Ring/EQ candidate applied cleanly on top of current main. Main's
short-span voice-bank consolidation, shared ARP Matrix modulation, detailed
Audio Engine warnings and opt-in oscillator-curve comparison are preserved.
No parameter IDs or gain compensation were introduced by this integration.

The complete native suite passes. All256 newly executed direct-Engine preset
renders exactly match the original corrected candidate's PCM hashes, using the
same 48kHz/256-frame three-note recipe, factory BPM as host tempo and eight
hashed resources. No captured audio is retained. This preserves that cohort's
measured gains and regressions; it is not a fresh claim of physical TI2 parity.

Native, ARM32 and ARM64 builds pass. The all-target wrapper reached its
1200-second execution limit after the resource/filter-visual phases. That
timeout is retained. Its previously unexecuted tail was then completed against
the same binary hashes: TI filter controls, skin/static panels, full host,
compact adapter, validator and compact host all pass. No completed phase was
repeated and no product assertion failed in the interrupted invocation. A
resume-launcher API error occurred before any test launched and is retained.

Both host suites pass18/18, including parameter restore and byte-identical
chunk re-save. Each retains three clipping warnings; compact additionally
has1723 unnamed reserved-slot warnings. Main's605 native fields,451 editable
fields and5728 internal/UI values are preserved. Compact advertises4009 slots,
with2286 bound. The eight packaged resources match the frozen cohort. These
are build/state/compatibility checks, not MPC sound or CPU qualification.
The [integration receipt](edm-parity-main-integration.json) records the exact
scope and provenance. No device installation or restart is part of this task.

The original limitations remain:71 level regressions, five newly near-rail
presets, eleven strong-boost response misses, a low-frequency Mid boundary,
and unresolved upstream source/saturation and wet-FX dependencies. The source
corrections and failed hypotheses remain available for further investigation.
