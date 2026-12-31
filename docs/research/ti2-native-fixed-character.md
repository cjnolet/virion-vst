# Native MAIN fixed Character construction and processing

`canonical_fixed_character::process` joins the actual compiler invocation for
Character selectors1,2,4,5,6 to native coordinate, coefficient, filter and gain
nodes. It reads the current canonical constructor records, tables, Y43 rate
word, geometry and histories. Coefficients are generated during each visit;
they are not taken from a fitted or context-free static bank.

The descriptor compiler now handles the original first-order, wet-add,
ordinary/scaled biquad, coefficient and curve-coordinate constructors. It also
executes the five fixed Character wrappers' four-port binding registration.
The wrapper prefix is authenticated against current canonical RAM. Its ports
and arguments retain the original interleaved read/write order, including
constructor aliases. The emission manifest identifies a Character invocation
with `model==noSource` and its actual wrapper address. Existing source0..7
invocations keep their original model identities.

Runtime nodes cover P5AAAD, P594A8, P595BD, P59525, P59587, P596A1 and P59725.
First-order coefficients support seven helper callbacks plus the direct
continuation; biquad coefficients support eight helpers plus the direct
continuation, including the scaled Character helper P59627. Unknown callbacks
reject the transaction. Discarded upper-row table reads remain observable.
Control writes retain their original order, including overwritten coefficients.
Only plain audio final images are coalesced inside individual filter nodes.

The filter nodes reuse the maintained Chorus buffer schedule, including partial
overlap, prefetch, history re-reads and wet-add ordering. It now admits even
vectors2..512; existing Chorus owners retain their own allocation limits. The
maintained dry/wet gain buffer also admits vectors through512 and shifts0..9.
Its gain ramp now wraps ADD state at56 bits. The extended original comparison
exposed the former missing wrap at512 samples/shift0; a native regression checks
the resulting sign transition. Smaller owners keep their existing bounds.

The complete Character transaction verifies its emitted descriptors, record
lengths, runtime links and invocation boundary before committing its output.
Missing words, invalid manifests, unknown nodes, insufficient journal capacity
and unsupported addressing leave the caller's journal/result unchanged. The
invocation uses linear incoming modifiers and requires filter buffers disjoint
from their constructor records. It allocates no memory during processing.

The joined comparison executes genuine original code relocation through
P57D81/P53B41, then P54C07 emission/binding, P54C2A census and P54C72 physical
allocation. Both on-chip and external code pools are covered. The original
executes the resulting relocated graph without replacement node bodies; native
processing uses its independently retained canonical RAM and compiler manifest.
The final graph stops at its actual caller continuation, before executing that
caller's body. It checks the complete physical P/X/Y image after construction,
census, allocation and every audio visit. No original RAM is borrowed to repair
the native state after a visit.

Optimized and UBSan cohorts pass:

- Joined Character:90 constructions,720 audio visits,1,038,090,960 exact checks.
- Dry/wet gain:32,768 cases,134,217,728 checked memory words,156 bypasses.
- Compiler/source compatibility:2,560 constructor alias cases,640 Character
  cases,352,255,176 checks, including existing real source-code relocation.
- Filter components:3,072 visits,3,221,228,544 exact checks.
- Coordinate/coefficient components:1,728 visits,1,811,941,056 exact checks.

All comparisons use provenance-verified FORCE_INTERPRETER archives and genuine
MMU mapping, with zero differences. Joined outputs are RAM and continuation;
the implementation does not promise every volatile register or condition flag.
The full native gate passes220 compiler invocations and all tests. Default
render compatibility against e27e46a is exact across15,360,480 bytes.

```sh
python research/check_canonical_fixed_character.py --force-interpreter \
  --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/provenance-verified-interpreter-build \
  --output /private/fresh-receipt.json
```

Add `--ubsan` for sanitization. The coefficient/filter component scripts and
`check_descriptor_compiler.py` retain separate qualification entrypoints.
Scalar receipts and limitations are indexed in
`docs/validation/ti2-native-fixed-character.json`; firmware and extracted
resources remain private. DSP Lab workspaces remove generated binaries/data.

This completes the native fixed Character invocation boundary, not the complete
MAIN graph, event/program ownership, streaming activation or full-preset parity.
`Effects::setTI2FixedCharacterResource` still reports its floating render boundary
as unqualified: that path does not own these canonical compiler/control records.
Ordinary `Engine::render` still uses approximations and has not been switched to
this graph. Removing all production fallbacks remains incomplete.
