# Investigator082: literal cached Grain sources

Firmware dispatch table567C9 maps Grain Simple model4 to5685F and Grain Complex
model5 to568ED. This component implements those literal source templates using
the maintained Wavetable phase/selector/sample operations and their original
control tables. It adds no replacement oscillator, inferred sample cache or
floating-point fallback.

Model4 executes pitch and sharpness production, the592A0 wrapped center curve,
592D2 exponential ratio,58F5C phase,5AFC4 retained scale, cached selection/sample,
5AF00 explicit fill and591EC window. Model5 halves the base increment, produces
two separated centers/ratios, prepares a unity-offset half-phase stream, scales
the two streams, applies independent positive/negative-detune drift and
in-place phase-shift histories, selects/samples each stream and executes the
same window join. Construction factories retain each actual constructor's
argument order and sentinel histories.

`grain_word::Resources::bind` borrows an immutable, caller-owned decoded
Wavetable resource and copies the authenticated13-word pitch warp,129-word
window and33-word spread tables. The resource parser accepts exactly541 bytes,
including its16-byte header. Firmware and resource payloads remain private.
`Graph::construct(4|5)` resets only graph-local histories. It does not reset the
shared random generator or canonical scratch. `restore` validates signed24
state. Copies own their histories and borrow the same immutable resources.

`Graph::process` consumes signed24 working controls, explicit original Y43,
Y17, Y59219 and Y545FD words, decoded-cache base and actual prefetched phase
tails. Complex mode additionally requires the actual X54146 drift token,
X5CCAA scale32768, X1E77 separation scale, X1F04 unity and X1F03 zero word.
Vectors are powers of two from2 through512. Output beyond the vector remains
unchanged. Internal FM input and final output can alias. Processing allocates
nothing and publishes output, phase/drift/shift/scale histories, cache flags,
canonical random state, primary Y34 and canonical YE only after the complete
visit succeeds. Y35–3B/XE–F/YF remain explicitly borrowed sampler scratch.

The fill node consumes a compiled **immediate**, not a pointer dereference.
Copying raw template1F03 through its constructor produces7939. The API requires
an actual compiled fill argument for model4; it never substitutes zero merely
because X1F03 normally holds zero. The automatic compiler's resolution of that
field remains open. Similarly, supplied phase tails and cache bases are real
original dependencies; missing values are rejected.

A separate076 compatibility delta factors its existing sample operation and
observable scratch publication into `wavetable_word::sampleVector`. Grain and
other advanced source adapters reuse that operation. It retains signed24
interpolation, full56 wrapping, nearest-even rounding, original cache selection
and explicit prefetch tails. Complete076 generated and24-recorded-context
regressions preserve their prior exact counts in both builds.

## Qualification

The maintained oracle runs the original interpreter with genuine MMU mappings
and rejects stderr, faults and fallback operation. Each O2 and O1+UBSan build
passes **2,335,754 exact checks** for the generated cohort and the separate
16-recorded-Y43 cohort. Each cohort executes128 scenarios per model with12
retained visits, covering frames2–512,100 available decoded wave identities,
FM branches, cold/retained random state, controls, all intermediate scaled/sample
words, final audio, canonical scratch and constructor state. It additionally
checks1024 randomized constructor argument sets per model. Recorded Y43 alone
is an actual-rate substitution; other context words are independently supplied
generated inputs, not complete captured live graphs.

Native synthetic and authenticated-resource modes pass512 retained visits per
model, independent copies, in-place output, preserved output tails, reset,
late sample failure rollback, ignored Simple controls, a discriminating
explicit-fill negative control and zero processing allocations.

The earlier untested helper-name prototype was corrected after reading every
literal template node. An original mismatch then exposed the unsupported
zero-fill assumption, which was removed. A separate oracle argument-order
mistake passed the source shift's output address as its shift amount; fixing
the actual constructor order resolved it. Failed recipes and scalar receipts
are retained privately. No thresholds were relaxed.

Shared divider publication and qualification against its immutable installed
pin remain pending. Automatic source descriptor/control binding, compiler,
cache allocation/bootstrap, graph-memory ownership, quality and outer-Unison
integration, normal voice scheduling, preset playback and hardware remain open.
This is a qualified development component, not complete TI2 playback.
