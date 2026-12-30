# Agent 010 — bounded Control Smooth Engine orchestration

This change joins the recovered raw receiver, 16-record scheduler and cadence
components to native Engine ownership. It does not establish complete audible
Control Smooth parity. Original-instruction evidence is inherited from agents
001, 006 and 007; this task adds native integration checks, not a new original
firmware/audio comparison.

## Implemented contract

`ti2_control_runtime::Runtime` owns one primary raw ingress and fixed consumer
registrations. Receiver ordinals remain canonical, including aliased callback
code. No native-unit inversion or guessed transfer curve is used. Unregistered
receivers return `unboundReceiver` before authored state or queue mutation. Mode
153 is built in; coverage distinguishes available metadata and actually bound
eligible consumers. Consumer publication is setup-only and rejects active queue
history. Metadata replacement preserves authored/current values and history.

The 64-frame global layout is the observed TI2 graph, independent of host block
size. Direct Engine rendering services each boundary at native 48000 Hz,
including silence and mode Off. Switching Off preserves queued history. Fresh
setup defines a native frame-zero epoch; absolute original instruction/sample
phase is not established. `prepare`/`panic` do not implicitly reset this control
history. Explicit fresh setup owns that lifecycle decision. Musical clock words
remain injectable with recovered signed cancellation; no tempo producer is
invented. Accepted nonzero voice starts join Note-mode flushing. Invalid and
velocity-zero note requests cannot flush.

Working-bank replay owns a separate copied scheduler and cannot modify primary
records or authored targets. Explicit external service allows a shared-bank
coordinator to avoid per-Engine duplicate clocks. `renderVoiceBank` and
`renderEffectsBus` do not autonomously service this new runtime: their owner must
call the coordinator APIs. Non-48000 native rates return `unsupportedRate`;
existing MPC host-rate SRC is a distinct wrapper concern. Service status only
reports resource/rate/ownership availability; binding coverage is separate.

`Patch::ti2ControlSmoothMode` persists the authored discrete 0–20 target. Sparse
and older dense documents default it to Off. Undefined values are rejected by
Engine and preset validation. Canonical 512-byte TI2 Single import retains raw
parameter 153 and original source identity; unknown values remain observable
and trigger an import warning rather than silent remapping. Transient queue
currents are not serialized as authored targets.

## Required wrapper/generator hooks

Append `ti2ControlSmoothMode` to generated parameter IDs; never insert or change
existing parameter indices/ranges. Type uint8, discrete integer 0–20, frozen
legacy default 0. Use canonical raw A153 for imported state. Only authored target
updates belong in wrapper persistence/host feedback. Raw target/current metadata
already resides in Ingress; this change does not add 1024 scalar schema fields.

Configure private firmware-derived metadata outside processing. Register each
verified raw receiver consumer explicitly. Bind original callback semantics to
the correct native downstream units; do not infer them from patch field names.
Shared voice-bank orchestration must own one primary service and explicit
working replay. Do not treat `ti2ControlServiceStatus()==applied` as complete
binding coverage. All public methods require one synchronized owner; publication
is not a concurrent mutation facility.

## Remaining qualification

No automatic audible DSP consumer binding is added here. Thus every downstream
receiver family beyond mode153 remains unbound unless its specialist explicitly
registers an evidenced callback. Whole OsTIrus repeated-edit audio, absolute epoch
qualification, tempo/transport clock production, bulk program-load ordering,
wrapper automation/state integration, hardware/ARM and CPU acceptance remain
open. No single helper, cadence observation or native unit test closes them.

## Validation

See the private scalar receipt
`private/ti2-completion-100/agent010/native-tests.json` in the campaign checkout.
Native tests use synthetic metadata to exercise ownership and API contracts;
they do not authenticate or replace private original-resource evidence. Tests
cover allocation-free services, repeated edits, Off-history service, explicit
missing/unbound/rate errors, metadata publication, signed musical cancellation,
independent replay, note admission, callback partitioning, mode-only patch edits,
authored persistence and canonical import identity. Disposable binaries use DSP
Lab `audio_workspace()` and are removed on completion. No firmware, tables or
reference audio are included in this patch.

Final native results: runtime O2 and UBSan both passed. Existing receivers,
cadence, smooth, preset, virus_import, engine and patch_update tests passed
(seven existing suites; patch_update checked 530 serialized fields). Compiler
used C++17, Wall/Wextra/Werror/pedantic, DSP Lab campaign headers and the macOS
SDK libc++ include path. All nine checks passed; original audio was not rerun.
Scratch workspace removal was verified after each completed batch.
