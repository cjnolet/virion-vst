# Canonical FX owner and original-word output transactions

`word_output::Runtime::process(input, visit, outputOwner, result, fxOwner)`
connects the qualified per-DSP `fx_global::Owner` to actual Ring and Frequency
Shifter graph visits. Retained program graphs executing on one original DSP
share that owner; each graph retains its own phase and filter histories. A
second executing DSP uses a separate owner. The overload snapshots the current
canonical marker/pair and replaces caller context copies, so stale per-program
copies cannot overwrite a pair updated by another graph or service.

The runtime publishes the selected graph's returned pair in the same successful
transaction as its histories, part state, descriptors and result. Failed visits,
including missing late POSTMIX coefficients, preserve the pair. Skipped prefixes
and graphs that do not consume the pair do not advance it. No marker increment,
per-graph seed or host-derived global-service cadence is introduced. Call the
qualified scalar service and random-vector node only at explicit original
scheduler events. Their complete automatic dispatch remains outstanding.

The existing context-input overload remains available for independent original
instruction checks. The new overload adds no allocation, file I/O, locks or
buffering latency. Callers serialize services and graph visits; this is not a
thread synchronization API.

Optimized and UBSan native tests pass 2,048 epochs each of two retained Ring and two Frequency Shifter owners,
with explicit interleaved scalar/vector services, zero/nonzero mix and frequency,
stale input contexts, first-use initialization, late failure/retry and output
retirement. All 8,192 successful visits equal the explicit-context composition
word for word, with matching pair/phase histories and zero tracked allocations.
The separate original-instruction qualification of the shared owner is recorded
in [agent062](agent062.md). These native composition checks do not establish
automatic original dispatch, full-preset audio parity or hardware performance.

The [validation receipt](../../validation/ti2-completion-100-fx-owner-integration.json)
records commands, source hashes and cleanup. A first test invocation used an
insufficient outer command timeout and produced no qualifying result; the final
optimized and sanitizer runs completed normally.


The Engine ring consumer now exposes the same canonical-owner overload. An
uninitialized FX owner rejects before draining original ring data; a late
POSTMIX failure retains the leased vector and shared pair for retry. Native O2
and UBSan checks compare successful retry output, final float decoding and pair
state with direct original-word composition for both Ring and Frequency
Shifter, then verify the ring was consumed exactly once with zero allocations.
See the [Engine/distortion integration gate](../../validation/ti2-completion-100-distortion-engine-fx.json).
