# Native TI2 transport start, smoothing and reset

`ti2_canonical_transport.hpp` implements the actual540D3/5F563 start receiver,
5F570 conditional stop,540D6 clock continuation,53F92 period smoothing,
53FEB/53FEE phase reset,5F3CD restart marker,5F3D1 reconfiguration and5F410
history clear. The cold-default catalog now invokes this native owner at540D3,
replacing its unsupported nonzero-input branch and duplicate stop-only body.

The owner preserves both original540D6 continuations: smoothing/reconfiguration
when the measured period fits, and phase/history reset with the original restart
marker otherwise. It uses live elapsed counters, phase words, smoothing/error
histories, actual fixed-point products, convergent rounding and24-step
non-restoring division. The reconfiguration path performs the real64-word
ascending and48-word descending clears with the incoming M4 addressing policy.
It reads current physical memory; no frozen response, generated event, generic
smoothing substitute or external success callback is used.

## API and transactions

```cpp
auto status = canonical_transport::process(entry, registers, read, writes);
```

The caller supplies the existing represented State (unsigned24 R/N/M,
signed24 data words and signed56 accumulators with24 fractional bits), actual
canonical RAM and pending ordered writes. The arithmetic scope is ordinary
unscaled, convergent DSP mode. Register carrier initialization does not itself
establish a valid original entry context. Actual modifier behavior remains
explicit through DSP Lab's maintained AGU implementation.

Reads consult the pending journal before backing RAM and preserve external X/Y
aliasing. Registers and writes commit together on success. Invalid input,
missing words, unsupported addresses or insufficient journal capacity preserve
the caller's state. Processing allocates no memory, invokes no firmware,
performs no host/peripheral I/O and advances no host or hardware clock.

The actual original start receiver can return without starting a clock, or
clear its pending state when it is already active. These are retained branches
of the TI2 algorithm, not substitute success paths. Unknown entry values fail.

## Qualification and limits

The maintained checker compares independent native RAM with authenticated,
unmodified FORCE_INTERPRETER/MMU execution through three retained visits per
scene. It checks every represented R/N/M/data/accumulator result, physical
memory, return-stack and loop balance, and pending interrupt state. All ten
entry positives and both actual540D6 continuation positives are required.

The640-scene cohort covers start/stop, active/inactive transport, counter
thresholds, retained clock histories, signed values, both modifier profiles,
phase reset and ordered history clears. Each optimized and sanitizer build
passes1920 visits and2,013,317,760 exact checks, maximum error0. Original
observations include267 smoothing visits,214 reconfigurations,245 restart
markers,22 retained-period branches and53 reset-period branches. The maximum
transaction has138 writes.

Native contracts separately check literal start/stop guards, phase and low-word
publication, a zero-gain smoothing history, all112 clear stores and returned
AGU state, missing/late/capacity/input rollback and zero allocations. A synthetic
active catalog callback verifies the new native540D3 binding through the real
cold-default callback owner. The uncut52F34 regression retains its authentic
zero-start catalog and explicit loader/control-leaf/paused-peripheral fixture;
it is not represented as a nonzero full-device startup comparison.

The final focused combined build passes all nine affected native suites:
transport, boot defaults, arpeggiator, release, echo, key scaling, global frame,
program messages and control ingress.

See the [scalar validation](../validation/ti2-native-transport.json) for final
receipts, the focused combined gate and preceding307-target/native MPC gates.
The latter precede this additive owner; a full308-target rerun or new hardware,
CPU or full-preset sonic result must not be inferred.

The first fixture attempt had leftover echo-fixture identifiers and did not
compile. The next comparison caught two misread immediate operands; both are
literal24 rather than24 shifted by16. Their corrections were checked against
the same original cohort. The failure receipts remain private alongside the
passing comparisons. No tolerance, original handler or fixture exclusion was
changed to hide those failures.

Run `research/check_canonical_transport.py` with firmware, original source/build,
`--force-interpreter` and a fresh output path; add `--ubsan --asan` for the
sanitized original and native contracts. Use the existing
`check_canonical_key_scale.py --boot-binding` for the uncut catalog regression.
DSP Lab removes disposable executables and working firmware images. Firmware,
extracted words and static listings stay private.

Incoming note dispatch, physical onset/legato, complete timer/serial epochs,
ordinary retained activation and remaining source/effect approximations remain
open. This owner does not establish complete fallback removal.
