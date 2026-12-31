# Native TI2 cold defaults and full-register receivers

This integration adds native receiver execution and the P52F34 cold-default
sequence to the canonical RAM path. It does **not** switch `Engine::render` to
the canonical path or complete removal of production approximations.

`canonical_receiver_services` joins the recovered ordinary, controller,
modulation-matrix, effect, lifecycle and cached-source receivers. It propagates
actual entry/reached return-stack and loop-address context through nested calls.
The 512-alias registry comparison covers every protocol byte, including aliases,
with 131,072 scenarios and 326,673,835 exact checks per compiler profile. These
are reference pre-visit component fixtures, not an independently retained whole
engine stream.

`canonical_control_ingress::process` implements P51A10 before CB4: actual base
stores, program-word eligibility, sixteen seven-word queue records, oldest free
sequence selection, existing-owner matching, smoothing and quantized modes,
coefficient bounds and the P51AF0 intervention. Program and data reads are
explicit; pending external RAM aliases also forward into program eligibility.
It retains every ordered store. The pre-catalog pressure and pitch descriptors
use actual native receivers, including P4FBB7's remap/table/gain path.

`canonical_input_mixer::process` implements the P55395 descriptor chain and its
P55435/P55440 output setup, ramp/constant stereo paths, accumulation, scaling,
rounding and returned state. P55948 publishes its actual gate/configuration and
calls that chain. The scaled accumulating ramp writes X during its loop and Y
for its last sample; external aliasing alone would hide this distinction.
Randomized fixtures exercise on-chip output banks as well as external RAM.

`canonical_boot_defaults::step` follows P52F34 at actual prototype, catalog-setup
and callback-return boundaries. It performs both P52F46 prototype replications,
512 ordinary and 257 system defaults, and the actual sentinel returns. Each
successful stage must be published to the same retained canonical RAM before
the next call. Its 16,384-entry indexed journal preserves control event order;
the prototype alone makes 8,696 ordered stores. Unknown words, callbacks,
addressing, exhausted budgets and journal capacity reject the stage atomically.
No successful unknown callback, captured post-entry RAM repair or normalized
control substitute is used.

The system path includes native volume/pan/routing, tuning, clock-ratio,
rate-configuration, interpolation/division, input mixer, program-vector,
notification and MIDI-dump calls needed by the qualified cold fixture. Some
other system branches explicitly reject: live hardware rate transitions,
RESET/STOP, active global pitch/transport variants and nontrivial mode-change
services. The cold-default result does not qualify those branches.

## Qualification

The reference uses the authenticated TI2 image, a genuine emulator MMU, fresh
allocation, ordered loader data, and the ten declared control-leaf calls.
Original P52F34 then executes uncut. Native RAM remains independent after entry;
every stage compares journal outputs and all returned R/M/N, X/Y data and A/B
registers. The final check compares the complete declared P/X/Y RAM image.
Condition flags and the firmware's complete stack/interrupt state are outside
the register carrier's promise.

The paused `PeripheralsNop` fixture is explicit. Its vector-control read is
sampled before entry. Its ignored write is checked as a command at the original
P4F175 execution boundary, rather than published as imaginary peripheral RAM.
There is no full hardware boot or live-peripheral timing claim.

| Cohort | Scenarios / callbacks | Exact checks | Result |
| --- | ---: | ---: | --- |
| Cold defaults, O2 and UBSan | 769 callbacks, 775 stages each | 43,362 boundary + 2,359,317 final each | zero error |
| Control ingress, O2 and UBSan | 4,096 each | 8,058,540 each | zero error |
| Active input mixer, O2 and UBSan | 2,048 each | 2,730,322 each | zero error |

Native tests also check missing inputs, journal capacity, explicit context and
budget failures, atomic publication, ordered duplicate stores and zero runtime
allocations. Full native regression and default-render compatibility remain
separate gates. Reproducible scalar evidence is indexed in
`docs/validation/ti2-native-cold-defaults.json`; firmware, extracted data and raw
reference diagnostics remain private.

```sh
python research/check_canonical_boot_defaults.py \
  --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/reference-build \
  --output /private/fresh-receipt.json
```

Use `--ubsan` for the sanitized profile, `--ingress` for P51A10 components or
`--input-mixer` for active P55395 components. Reference runs require genuine MMU
mapping; a failed shared-memory setup invalidates the run.
