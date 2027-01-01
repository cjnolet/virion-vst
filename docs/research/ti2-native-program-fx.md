# Native retained program control and audio FX calls

`Engine::processTI2CanonicalProgramFX` connects the actual E04 control and E65
audio supervisor bodies to the admitted native threaded FX graph. The complete
visit runs the actual phase/common-control prefix where applicable, geometry
producer, current-program signal publication, native graph, signal return and
cost accounting. No firmware instructions execute in the production path.

Each visit authenticates its current compiler manifest, owner identity,
records and executable words. The graph callback repeats admission after the
supervisor prefix, reading that prefix's provisional stores before backing
memory. No cached binding can survive an intervening code or owner mutation.
Empty graphs still require the actual retained terminator and program identity.

The caller supplies the actual entry SSH, loop address and arithmetic-mode
projection. These supervisor bodies jump directly into their graph after their
geometry JSR returns. The graph retains that caller context, and its native
owners construct their qualified nested contexts. The native state carrier does
not reconstruct full SR, peripheral timing or a complete hardware return stack.

Registers, the pending canonical journal and value-owned receiver state publish
together after the supervisor return succeeds. Missing post-graph cost words,
unknown graph bodies, changed executable code, invalid ownership and capacity
failures reject the entire visit. In particular, late rejection cannot leave
the supervisor prefix or a successfully processed graph output published.

The new contract includes a real forwarded input: the gain node reads X1F02
after the supervisor publishes X1F4F there. It checks both supervisor roles,
changed code between visits, stale identity, missing late cost data, required
stack/mode context, journal capacity and zero allocations. Its synthetic code
payload tests structural admission only; firmware comparisons qualify the
separate arithmetic and compiler-to-supervisor connection.

The contract and the existing copied-code FX contract pass ASan/UBSan with
stable source hashes, no processing allocations and removed build workspaces.
The first contract build exposed nonassignable reference members in the
transaction's service carrier; borrowed inputs now use pointers so value-owned
dependency state can publish through the existing supervisor transaction.
The next contract exposed a fixture-only external table mapping error:
Y4F000 is an external physical alias, not a distinct on-chip Y key. The fixture
now uses the actual shared key. Both failures remain in the private receipts.

```sh
python research/check_canonical_compiled_fx.py --program-frame --force-interpreter \
  --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/provenance-verified-interpreter-build \
  --output /private/fresh-program-fx-receipt.json
```

Add `--ubsan` for the sanitized original comparison. Each construction scenario
starts from its declared original entry fixture. Native and original RAM then
evolve independently through actual 5513D/55177 construction and four retained
supervisor calls per constructed control/audio gain graph. The probe authors
the declared caller/prefix inputs on both banks before the first call. Every
physical P/X/Y word, all R/N/M registers, four data registers and both
accumulators are compared, along with original LA/LC, final RTS depth and
absence of pending interrupts. Original results never repair native memory
between construction and the four calls. This does not assert retention across
separately initialized construction scenarios.
The preexisting direct three-role graph cohort remains independently runnable
without `--program-frame`.

Optimized and UBSan comparisons each pass 256 actual construction calls and
1,024 supervisor calls, covering four retained frames per constructed graph
and 512 visits to each supervisor role. Each build passes 1,342,215,680 exact
checks with zero differences, 5,136 real code stores and 85 code-cache-miss
cases. Both require matching qualified interpreter archives and the genuine
MMU mapping diagnostic. The phase gate varies independently of the selected
supervisor role. Source hashes remain stable and generated seeds, native
resource fixtures, reference binaries and build workspaces are removed.

The default renderer remains identical across 15,360,480 bytes against
`1f57782`. That comparison is same-platform compatibility only.

The final combined `make -j6 all test` gate passes all tests with 231 compiler
invocations and stable source hashes. Its DSP Lab workspace and temporary
build link were removed. The default-render probe's exported source and build
workspaces were also checked absent. Scalar results, complete private receipt
hashes and retained failure findings are indexed in
[the validation receipt](../validation/ti2-native-program-fx.json).

This is a concrete control/audio call composition, not a complete DE0 frame.
The canonical supervisor now also implements the special audio owner through
53E14, the 543D0 work-mode transition, alternate voice scheduling, pending
activation and source-buffer ownership; see the
[activation dependency contract](ti2-native-supervisor-activation.md).
Complete work/voice scheduling, MIDI/event ownership, unsupported selected
modern MAIN bodies and ordinary streaming activation remain unfinished.
Ordinary `Engine::render` still contains
approximations. This change does not establish removal of ALL fallbacks,
full-preset parity, host acceptance or hardware timing.
