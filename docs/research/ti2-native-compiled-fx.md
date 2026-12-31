# Retained compiler graph admission to native FX

`Engine::prepareTI2CanonicalFXBindings` connects a retained construction Plan to
the qualified native FX code-cache bindings. It checks the actual current
program identity, selected graph root/length, every runtime record, native
constructor ABI and stop continuation. Actual executable P words must match
the caller's authenticated immutable original image. Unknown graph bodies,
modified executable words, missing resources and stale metadata reject the
complete preparation; no different processor is selected.

Pending canonical X and P stores forward before backing memory reads, including
actual external aliases. Bindings and entry address publish only after the
whole graph is admitted. Setup and processing allocate no storage. The caller
retains the corresponding canonical bank and code-cache epoch, and must
invalidate/reprepare bindings after code changes. This is not an automatic
program/event lifetime manager.

## Executable words and shared prefetch storage

Original57D81 reserves `length+1` words: one debug header and `length`
executable words. It also copies one following prefetch word beyond that
reservation. A later allocation can replace that prefetch slot with its own
header. Treating the entire copied span as immutable executable code wrongly
rejects genuine retained control graphs.

The native descriptor specs retain the original copied count, while code
admission and valid return-site ranges exclude that final prefetch word.
Executable corruption still rejects. Native contracts explicitly allow the
next debug header in the prefetch slot and use a different sentinel binding
and entry to verify atomic output preservation on late rejection.

The first firmware join failed at test3, graph0, where the prefetch slot at
78017 contained the next real debug header200. Full construction memory and
register comparison had already passed. The failure and precise diagnostic
are retained; the correction follows the actual allocation/copy boundary.

## Qualification protocol

The native contract runs actual construction, pending code admission, code and
owner rejection, canonical publication and native gain processing. Its code
payloads are explicitly synthetic structural fixtures; separate original
firmware comparisons establish DSP arithmetic and real copied-code behavior.

The private original probe executes complete5513D/55177 construction calls
with actual allocation, emission, relocation and shrink. It then admits and
processes each constructed gain graph through the public Engine methods.
Each scenario starts from its declared original entry fixture. Native RAM then
evolves independently through construction and its subsequent graph visits;
original results are never copied to repair it within that scenario. This does
not assert retention across separately initialized construction scenarios.
Entry registers and trampoline are explicitly authored on both
sides after the complete constructor register comparison.

The cohort varies control/audio graph roles, original code-cache placement and
miss behavior, raw modifiers, scalar control/input/output aliases and retained
canonical publication. Every physical P/X/Y word and State register is checked
after construction and each processed graph. Processing stops at its real
supervisor continuation, before that continuation executes. It does not claim
complete supervisor/frame/host execution, flags or peripheral timing.

Optimized and UBSan comparisons each pass 256 construction calls followed by
384 graph visits, with 671,107,840 exact checks and zero differences. Each
graph role contributes 128 visits. The cohort includes 5,136 code stores and
85 code-cache-miss cases. Both runs require the actual MMU mapping diagnostic
and the matching qualified interpreter archives. The native contracts also
pass ASan/UBSan, including zero allocations and atomic rejection.

```sh
python research/check_canonical_compiled_fx.py --force-interpreter \
  --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/provenance-verified-interpreter-build \
  --output /private/fresh-compiled-fx-receipt.json
```

Add `--ubsan` for the sanitized original comparison. Generated seeds,
resource fixtures and binaries use DSP Lab workspaces and are removed after
each run. Private receipts preserve the source, firmware, library and
dependency hashes, original commands, failed admission and cleanup findings.

The final combined `make -j6 all test` gate passes all tests with 230 compiler
invocations. Source hashes remain stable and its build workspace and temporary
build link were removed. The default renderer remains identical across
15,360,480 bytes against `741a9bc`; this establishes same-platform compatibility
only. Scalar results are indexed in
[the validation receipt](../validation/ti2-native-compiled-fx.json).

An optional local instruction-decode receipt was overwritten during a later
body inspection. Its earlier digest and the loss are retained separately;
that decode is not counted as retained qualification evidence. The original
numerical comparison, sanitizer, gate and compatibility receipts are intact.
The inspected listings and generated decoder binary were removed.

## Remaining production work

Admission currently recognizes the nine qualified native threaded FX bodies.
Selected modern MAIN processing and other graph bodies require their concrete
native adapters. Complete program/event ownership and streaming activation
remain unfinished. Ordinary `Engine::render` still uses approximations; this
join does not establish removal of ALL production fallbacks or full-preset TI2
parity.
