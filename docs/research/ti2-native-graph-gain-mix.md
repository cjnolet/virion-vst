# Native MAIN gain, mix and shifted ramps

`canonical_graph_nodes` implements the actual P5EE65 control-gain producer,
P5AF96/P5AFC4 shifted ramp variants and P5AFF2 wet-add buffer node. These bodies
use the shared DSP Lab arithmetic/addressing mechanisms through the existing
canonical machine. They retain actual R/N/M and data/accumulator scratch needed
by their caller. This is native algorithm dispatch, not instruction execution.

`canonical_graph_nodes::Services` supplies the concrete graph dependency for
`canonical_program_supervisor::process`. Missing graph nodes and other call or
segment dependencies reject explicitly. The graph budget admits exactly its
declared number of nodes, including a continuation reached by the final allowed
node. Missing memory, unknown continuations, exhausted budgets and journal
capacity reject the whole visit without publishing partial prefix/node stores.

The reference harness covers each body and a separate joined path through
P0F59, the actual node, P0F60 and P55267 ring-meter return. Original code remains
uncut. Independently retained native P/X/Y RAM is seeded from the declared fresh
MMU allocation and loader image, then changed only by authored fixture writes
and native journals. It is not refreshed from original pre-visit RAM. Fixture
registers describe each component entry; this is not a complete boot or frame.

Optimized and UBSan joined cohorts each pass1,024 scenarios and1,073,772,544
exact checks. They cover vectors64..512, current/previous targets, shift modes,
on-chip linear modifier encodings and supported circular M0 modes. Checks cover
the entire physical P/X/Y image, all24 R/N/M words, X0/X1/Y0/Y1 and A/B. The work
cohort checks complete original RTS depth. Condition flags and the full hardware
stack are not outputs of the native register carrier. The separate component
cohort passes the same count. These are prescribed component/graph contexts,
not arbitrary alias, full-preset or hardware timing qualification.

The focused Make gate passes the graph-node, supervisor and work/voice-graph
tests, including nonzero audio, rollback after prefix publication, exact node
budget admission and zero allocations. The prior complete native gate remains
the220-compiler gate at4223fcf; the additional focused gate is not described as
a new complete221-compiler run. This addition is not included by the ordinary
renderer, so it does not activate production fallback removal.

```sh
python research/check_canonical_graph_nodes.py --force-interpreter --work-call \
  --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/provenance-verified-interpreter-build \
  --output /private/fresh-receipt.json
```

Omit `--work-call` for component entry and add `--ubsan` for sanitization.
Receipts are indexed in `docs/validation/ti2-native-graph-gain-mix.json`.
Generated seed/binary/build workspaces are removed; source hashes and scalar
results survive. The independent recovery checkout is preserved unchanged.
Complete MAIN effects, program/event ownership and streaming activation remain
unfinished. Ordinary `Engine::render` still uses approximations.
