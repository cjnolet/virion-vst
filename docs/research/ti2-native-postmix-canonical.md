# Native canonical postmix and supervisor return

`canonical_postmix` implements original P55440/P55452 destination descriptors,
P505DC mixing, P50503 stereo routing, P55293 destination retirement and P563C6
graph entry. It preserves the actual canonical source/route/control/history
words, external bank aliasing, descriptor add/replace state and ring strides.
Its original constant and ramp schedules retain their distinct X/Y write order.
No floating gain adaptation or sample normalization is applied.

`canonical_postmix::Services` joins these bodies and the recovered gain/mix/ramp
nodes to the supervisor's graph dependency. The comparison executes the actual
P0F59 prefix, P563C6 postmix graph and P0F60/P55267 return. Unknown descriptors or
callbacks remain rejected dependencies. Exact-budget continuation admission is
covered. State, callback policy and RAM journals are transactional; rejection
after an earlier prefix or channel leaves the caller's state unchanged.

The reference uses the uncut original code with genuine MMU mapping and SC5
initialization. Native canonical RAM starts at the declared fresh allocation
and loader image, then independently retains all prior native stores. Authored
fixture writes set each component's input context; no original pre-visit bank
is copied back into the native owner to repair it. This remains component
qualification, not a complete boot, stream, preset or hardware timing test.

Optimized and UBSan supervisor cohorts each pass3,072 scenarios and3,221,317,632
exact checks. These cover all six entries,512 stereo graph visits, low/internal
and external destinations, circular source modes, mono/stereo and secondary
routes, sentinel/constant/changing gains, add/replace descriptors and retirement.
The full physical P/X/Y image and all R/N/M, data and accumulator registers are
checked. Complete original work-call RTS depth is asserted. Condition flags and
the complete hardware stack are not native outputs. The separate direct
component cohort passes the same scenario/check count.

The focused native Make gate passes postmix, graph-node, supervisor and existing
work/voice-graph tests. It covers nonzero stereo output, missing routes, late
unknown callbacks, capacity, exact one-node budget, prefix rollback and zero
allocations. The preceding full native gate remains220 compilers at4223fcf;
this four-target focused gate is reported separately.

```sh
python research/check_canonical_postmix.py --force-interpreter --work-call \
  --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/provenance-verified-interpreter-build \
  --output /private/fresh-receipt.json
```

Omit `--work-call` for direct component entry; add `--ubsan` for sanitization.
Scalar receipts are indexed in `docs/validation/ti2-native-postmix-canonical.json`.
Generated seed/binary/build workspaces are removed. The independent recovery
checkout is preserved. Complete MAIN effects, program/event ownership and
streaming activation remain unfinished; ordinary `Engine::render` still uses
approximations. This component does not establish removal of ALL fallbacks.
