# TI2 Phaser integration

## Native-control follow-up

The current control/admission behavior supersedes the resource-absent
compatibility policy recorded below. Existing MPC Phaser editors use original
raw212–218, including the full 0–127 frequency axis and stages0–5; Desktop Mix
uses raw213. Legacy physical carriers no longer determine authored native
coordinates. Old normalized Phaser automation needs remapping.

A selected native wet processor or possible Mix receiver now requires its
private v2 resource, 48 kHz engine rate and supported topology. Engine admission
rejects missing resources or incompatible profiles atomically. Fresh dry native
Phaser without a Mix route remains usable without this resource. The ordinary
effects path cannot substitute the legacy processor for native Phaser metadata.
Helper voice-bank provisioning copies the immutable tables to satisfy the same
admission contract without copying the main effect history.

Original allocation/reset scheduling and fractional matrix automation remain
unqualified. This follow-up does not establish complete TI2 sonic equivalence.

## Earlier integration evidence

Virion connects the recovered Phaser word processor, coefficient/control
tables and stereo scheduling to its normal shared effects bus. Hardware
qualification remains open. The prerequisite DSP Lab revision
[`7fdcc3e4ae6e773a8223a68c13a86b2e2f5671ad`](https://github.com/freqheads/dsp-lab/commit/7fdcc3e4ae6e773a8223a68c13a86b2e2f5671ad) is published and pinned in
`requirements-dsp-lab.txt`. A fresh remote installation verified the exact commit
and packaged fixed-filter headers.

## Resource and routing

Build with `scripts/build_mpc.py --sdk /path/to/sdk --target native
--ti2-phaser /path/to/private-resource` (one command). The optional resource is
copied to `Content/ti2-phaser.bin`. The native sequence renderer accepts the same
`--ti2-phaser` flag at 48000 Hz. The resource must use the bounded v2/48 kHz
format; truncated files and trailing bytes are rejected. Extracted tables remain
private and are not distributed in this repository.

The normal 48 kHz path runs after Chorus and before Delay, on the shared stereo
sum rather than per voice. Missing resources and other rates keep the existing
profile-dependent behavior. Expanded and research profiles retain their existing
processors. Adding this asset does not enable those profiles.

## Controls and state

Import retains all seven raw Phaser control coordinates, including frequency
125–127, which share the historical public 18 kHz carrier value. A subsequent
frequency gesture replaces the retained coordinate; editing another control
does not. Native v2/v3 presets and MPC snapshots preserve this metadata. Old
projects use frozen metadata defaults. All prior 5,843 internal parameter indices
remain fixed; nine read-only metadata fields bring the total to 5,852. There are
529 native fields and 202 editable parameters.

Matrix destinations 102–107 drive mix, rate, depth, frequency, feedback and
spread. Virion rounds these native offsets to bounded seven-bit coordinates.
This is an explicit native automation policy; original fractional receiver and
automation equivalence remain unqualified.

## Runtime policy and remaining qualification

A fresh positive wet value allocates the processor even on silence; a fresh
zero Mix remains dry and unallocated. Once allocated, zero Mix returns exact
dry output while phase and history continue. Explicit reset starts at phase
zero. Processing retains its 64-sample vector cadence across callback splits
and adds no lookahead or render allocation. The normalized float bridge rounds
to signed 24-bit words and saturates, then divides output by 8388608.

These lifecycle and float-ingress policies are native implementation choices.
Component word/state checks and bus activation do not establish complete TI2
sound equivalence. Original lifecycle, fractional automation, full-chain levels,
hardware CPU and listening acceptance remain required. Character, Filter Bank,
Smooth Mode and the other outstanding Single-mode capabilities remain in scope.
Multi mode and external-audio-dependent functions remain excluded as described
in the [user guide](../../mpc/Virion/README.md#single-mode-and-multiple-instances).

## Local validation

The [scalar receipt](../validation/ti2-phaser-integration.json) records the tested
source hashes and remaining gates. The full native suite, actual-resource Phaser
UBSan checks, adapter suite with its required minimal-resource fixture,
feature-state test, worker suite and full actual-resource worker suite pass.
The focused wrapper test with `--phaser-resource` observes Phaser work and exact
direct/worker output at the declared latency at 48 kHz and 44.1 kHz host rates.
CLI tests cover valid/malformed resources, unsupported rates and output aliases.
Resource-absent compatibility remains exact against the pushed base for the
declared 15,360,480-byte native cohort.

All 3,584 acquired preset occurrences were audited: 2,899 eligible and 685
excluded. Mapping, snapshot, serialization and finite-output checks pass. All
994 eligible presets requesting Phaser show wet work with the resource supplied
(75 EDM and 919 User). Execution is not a sound-fidelity measurement. The strict
activation gate still fails on Character and Filter Bank cases and three Chorus
cases with silent upstream ingress. Character counters also have the previously
documented Analog Boost instrumentation limitation.

Two unsuccessful test setups remain in the private receipts: supplying waveform
resources to an adapter suite that expects them absent, and a CLI fixture with
an event beyond its render length. The corrected fixtures pass. Temporary build
binaries, audio and workspaces were removed. No plugin was installed or host
restarted. The full SDK host was not rerun for this branch; its existing transient
state failures remain unresolved.

## Integration with current main

The integration retains public main `e774102` and its qualified filter-resource
safeguard and level-parity documentation. The dependency is now published on
DSP Lab's `codex/ti2-phaser-fixed-filters` branch. A fresh GitHub install verified
commit `7fdcc3e4ae6e773a8223a68c13a86b2e2f5671ad` and the packaged headers.
The full native suite, upstream resource-guard tests, actual-resource Phaser
UBSan checks, adapter feature-state check and focused Phaser direct/worker test
all pass against that installed pin. The receipt retains the earlier full
adapter, worker and corpus cohorts separately. Temporary build artifacts and
installation targets were removed; no plugin was installed or host restarted.
