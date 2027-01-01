# Native supervisor work call and voice graph

`Engine::stepTI2CanonicalWorkVoiceGraph` joins the actual P0F59 work-call prefix,
native P563DD/P56421 voice graph, and P0F60/P55267 return. It uses the same
canonical RAM identities, current controls, source history, OSC3, filter/output
passes, replay queue and packed physical voice state as the existing native
voice-graph entry.

The caller publishes each successful stage's journal into the same retained
RAM bank before the next step. A cursor tracks prefix, voice nodes and return;
no complete graph is forced into one oversized journal. The native supervisor
shares its prefix/return bodies with this staged path. Source and control stores
retain order, while only the already-qualified audio stages use final-image
coalescing. Missing words, capacity, graph rejection, unexpected continuations
and exhausted budgets reject the current stage atomically. This does not undo
previous successful stages that the caller has already published.

The [retained P565BA path](ti2-native-compiled-work.md) also accepts an
actual compiler plan and follows the live records published by P543D0.
`Engine::processTI2CanonicalRetainedWork` joins a single original work
transition or work call to the same dispatcher. In that entry point the
supervisor runs the prefix and ring-meter return once, and the threaded
nodes use its pending allocation and RAM stores. The single-call interface
shares the supervisor's fixed journal capacity. In the 512-frame mixed
reference case it rejects capacity without publishing. The staged interface
passes that comparison with 8,513 ordered stores across 16 stages.

Use `Cursor::forTransition()` to begin the staged path at P0F51, or pass
`0x543d0` for its already selected transition. Allocation and the live
record copy publish before the P0F59 prefix. When P543D0 temporarily
changes block geometry, restoration follows the P0F60 return in a separate
stage. All stages use the same live program and work-record identity.

The P55267 ring meter reads the actual supplied R7 and canonical ring words.
Native elapsed CPU time, host block sizes and guessed hardware responses are
not substitutes for those inputs.

The joined comparison starts the original with a genuine JSR to P0F59, follows
the uncut voice graph and returns through P0F60 to the actual caller. It checks
proper five-bit SC initialization, JSR depth and complete RTS depth. Native RAM
remains independent after each declared fixture setup; it never borrows an
updated original voice bank to repair a result.

The initial optimized cohort passes 4,096 visits and 47,941,892 exact checks,
including 72,768 controller replay callbacks and 1,368 packed-state visits.
These are canonical RAM and native-continuation results. The voice graph still
does not promise every original volatile register, condition flag or complete
interrupt/stack state. The register carrier, ordinary arithmetic profile,
linear incoming modifiers0..5 and explicit source/control geometry retain their
existing qualification limits. This is not full-preset audio, MAIN FX, live
peripheral timing, or normal-renderer activation.

The native supervisor's separate component cohort covers 3,072 scenarios and
3,221,317,632 exact full-register/RAM checks. It includes eleven concrete
helpers, empty graphs, accounting/phase/idle paths and executed, skipped and
retired voice-loop cases. Its DE0 cohort explicitly stops at53859 before the
first tail call; it must not be described as a complete frame comparison.

```sh
python research/check_canonical_voice_graph.py --work-call --replay --packed \
  --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/reference-build \
  --output /private/fresh-receipt.json
```

Add `--ubsan` for the sanitized cohort. The joined script also runs native stage
publication, late rejection, capacity/budget rollback and zero-allocation tests.
The comparison resource bank is private and all generated binaries/data live in
DSP Lab workspaces that are removed on completion. The ordinary `Engine::render`
path remains unchanged and still contains approximations.

The optimized and UBSan joined cohorts both pass the same 47,941,892 checks.
The complete combined native regression gate passes 217 compiler invocations
and all tests. The default-render compatibility probe remains byte-identical
across 15,360,480 bytes against 8524bfb; this is compatibility, not TI2 parity.
Receipts and limitations are indexed in
`docs/validation/ti2-native-work-voice-graph.json`.
