# Native FX bodies with retained code-cache context

`canonical_fx_code::Bindings` associates the nine qualified native threaded FX
bodies with their actual retained runtime addresses. It names each concrete
source/constructor ABI and exact body length. Setup rejects unknown identities,
wrong lengths, invalid physical ranges, conflicting duplicate bindings and
overlapping bodies. The caller authenticates the resource/code-cache epoch;
this type does not infer one from a patch or a host block size.

`Engine::processTI2CanonicalFXGraph` accepts that explicit binding set. A copied
runtime address selects its concrete native C++ body. The shared-LFO owner uses
the actual copied wrapper's flush return PC. The matrix wrapper maps its two
actual JSR return sites while keeping the original nested helper frames and
actual previous loop address. Existing fixed-entry calls retain their original
source-site contract. The native path never interprets or executes code words.

When a binding set is supplied, an absent runtime address rejects. It cannot
select an unbound fixed source address as an alternate path. Registers, pending
RAM and callback state retain whole-graph rollback on a late missing word,
unknown target, capacity limit or exhausted node budget. The scalar native test
checks real signal forwarding and the original polynomial's null endpoint,
explicit return-PC mapping, zero allocations and these rejection boundaries.

## Reference protocol

The comparison authors exact authenticated wrapper-body copies in both P
apertures, then runs the uncut original chain. Native RAM remains independent
after setup. These fixtures qualify copied runtime context; they do not claim
to execute the complete original graph allocator or compiler in that same run.
Those have their separate construction/relocation cohorts.

Each fixture preserves the actual incoming stack, loop address and arithmetic
mode projection. Retained allocated layouts run four frames; low/internal part
layouts retain their existing first-frame-only scope. Physical P/X/Y memory,
registers, native continuations, all five graph nodes, descriptor families,
waveform choices and late rollback interventions remain checked.

The original interpreter executes a whole `DO` loop recursively. Polling only
between outer `execInterpreter` calls cannot witness its inner callbacks. The
initial polling receipts therefore fail their callback-observation requirement
and are retained as invalid observation attempts, not DSP parity results. The
final probe uses the already-qualified FORCE_INTERPRETER/DEBUGGER=1 archives
and their proven inner-DO instruction observer, with genuine MMU mapping.
Its observer reads actual DSP registers and stack storage without modifying
them. Firmware, copied code, seeds and reference binaries stay private.

An initial C++ probe build rejected a hexadecimal subtraction without token
spacing. The first scalar contract also assumed a neutral gain where the real
5EE65 polynomial gives17/512. Both failed attempts are retained; the corrected
contract checks input1/4 against the exact17/2048 output. No DSP arithmetic was
changed to satisfy that assertion.

Final optimized and UBSan comparisons each pass1,280 delay visits and1,280
reverb visits, with zero differences across1,345,193,921 and1,345,872,033
physical-memory/register checks. Each mode matches24,384 actual callback
contexts, including complete State registers, SSH and LA. Return-site witnesses
cover64 shared-LFO calls,23,040 matrix-source calls and1,280 matrix-publication
calls. All four publication-gate combinations contribute320 frames each;
expected and observed publication counts agree. Earlier positive-only fixture
receipts retain the finding that initialization overwrote the first gate
intervention. The final recipe places and verifies those writes afterward.

Both modes cover640 on-chip and640 external code-cache frames and64 late
rollback interventions. The established fixed-entry O2/UBSan graph cohorts also
pass. Native ASan/UBSan contracts and the complete229-compilation native gate
pass. Default rendering remains identical across15,360,480 bytes against8566088;
that is compatibility, not TI2 parity. Scalar receipts and failed-attempt
findings are indexed in `docs/validation/ti2-native-relocated-fx.json`.

```sh
python research/check_canonical_relocated_fx_graph.py --component both \
  --warm-frames 4 --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/reference-interpreter-debug-fresh \
  --output /private/fresh-relocated-fx-receipt.json
```

Add `--ubsan` for the sanitized comparison. The matching debugger-enabled
archive provenance is required; ordinary debugger-disabled archives reject.
All generated seeds, body copies, binaries and build scratch were removed.
The temporary decoded instruction listing was removed after preserving its
hash and replay recipe. Private source resources and dependency environments
remain available for the continuing reconstruction.

## Remaining production work

Bindings currently require the caller's authenticated runtime identity and
code-cache epoch. Compiler-manifest admission, complete program/event lifetime,
selected modern MAIN bodies and streaming activation still require their own
native composition. Ordinary `Engine::render` retains approximations. This
component does not establish removal of ALL production fallbacks, complete
preset parity, host acceptance or hardware timing.
