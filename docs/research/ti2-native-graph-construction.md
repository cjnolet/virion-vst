# Native TI2 graph construction

`Engine::constructTI2CanonicalGraph` joins the actual P5513D control-graph and
P55177 audio-graph construction calls. Each call performs native linked
allocation, descriptor emission and binding, real code-cache relocation, and
storage shrinking. It writes the real roots, lengths and continuations into
the caller's retained canonical bank. The returned plan belongs to one actual
program identity; it does not own or replace the shared allocator or code cache.

The compiler supports the actual startup MAIN root56525, all seven MAIN
selector tables, nested distortion selection, original conditional regions,
compiler flag stores and recovered source/effect constructor catalog. Current
Y17 is an explicit optional input, required when its constructor is reached.
Missing words, unknown constructors and unavailable storage reject the complete
transaction. No replacement signal-processing path is selected.

Effect-wrapper metadata is additive. Fixed Character invocations retain their
existing source manifest with `model=noSource`, and the same actual binding
frame also publishes effect-wrapper metadata. A single real finish closes both
records. Existing Character prefix authentication and generic journal access
remain in place. This preserves the previously qualified Character processor
and the typed oscillator-source manifests.

On-chip P publication uses the explicit `combinedJournal` layout with the actual
0x20000 external split. P headers, descriptor patches and code bodies retain
their original store order. The legacy separate code-publication API remains
the default. No firmware instructions execute in the production implementation;
reference instructions are used only by private comparison probes.

## Qualification protocol

The constructor probe calls the public Engine entry with independent native
memory. Each original call runs uncut through allocation, emission, relocation
and shrinking. It compares the complete physical P/X/Y image and all data,
address, modifier and accumulator registers. The original status register and
interrupt/peripheral behavior are outside that native register contract.

The separate catalog cohort uses already-relocated descriptors. It covers the
recovered constructors, wrapper binding, current selector limits, disabled and
fractional coordinates, fixups, current Y17 and compiler flags. It does not
replace the real relocation/allocation cohort. Fixed Character and legacy
source/code-publication regressions remain required after this compiler change.

The first sandboxed constructor attempt reported equal numerical results but
failed the required MMU diagnostic. That run is rejected as reference evidence;
its receipt and cleanup result are retained. Qualified comparisons require the
published DSP Lab pin, source/header-verified FORCE_INTERPRETER archives and
genuine memory mapping. Seeds, extracted resources and test binaries stay in
DSP Lab workspaces and are removed after each run. Only scalar findings and
hashes are published.

The expanded source regression first rejected54DFE because its earlier fixture
had no initialized branch-fixup table. Previously that constructor was unknown
and skipped by discovery. The corrected fixture supplies the real table on both
sides and compares its stores, preserving all earlier alias inputs and RNG
order. The optimized source regression then passes352,337,416 exact checks;
this is a fixture correction, not a relaxation of native missing-memory policy.
The initial failure and diagnostic receipts remain retained.

Final optimized and sanitized construction cohorts each pass256 complete calls
and268,443,136 exact whole-memory/register checks. Catalog cohorts each pass
12,288 cases and403,008,960 checks. The corrected source-compiler regression
passes352,337,416 checks in each build; legacy relocation/publication passes
103,769,600. Native ASan/UBSan contracts and the complete228-compilation
`make -j6 all test` gate pass. All reference runs use genuine MMU mapping.

The same-platform default-render probe is identical across15,360,480 bytes
against921194d. This is compatibility, not TI2 parity. Receipts, interrupted-run
findings, hashes and limitations are indexed in
`docs/validation/ti2-native-graph-construction.json`. Owned build workspaces,
seeds, binaries and the temporary build link were removed.

```sh
python research/check_canonical_graph_construction.py --force-interpreter \
  --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/provenance-verified-interpreter-build \
  --output /private/fresh-construction-receipt.json
```

Use `research/check_constructor_catalog.py` with the same arguments for the
catalog cohort. Add `--ubsan` for each sanitized comparison.

## Remaining production work

Construction is not processing. Selected modern MAIN effect bodies, complete
program/event ownership, relocated runtime caller-context composition and
streaming activation still need their concrete
native composition. Ordinary `Engine::render` continues to use approximations.
This work does not establish removal of ALL production fallbacks, full-preset
sonic parity, host validation or hardware performance.
