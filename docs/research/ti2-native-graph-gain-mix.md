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

The MAIN output node check uses `--main-output-nodes`. It verifies the native
P594A8 coefficient calculation and high-pass callback P594CD, P59525
first-order audio filter, and P5AF5F dry gain. The adapter uses the existing
coefficient, filter and gain kernels and preserves their returned address,
index, modifier, data and accumulator registers. The reference checks the
original continuation after each node with independently retained native RAM.
Its 288 scenarios include both direct and callback coefficients, two- to
512-word filter and gain vectors, signed offsets, linear modifier encodings,
in-place and separate audio buffers, and 24 unity gain bypasses. Optimized and
UBSan comparisons each pass 301,998,528 exact checks using genuine MMU mapping.
Three rejection controls preserve registers and the existing journal when a
callback is unsupported, a filter input read fails, or a gain write is full.

`--main-analog-boost` verifies the P5BA12 control interpolation and P57C8D
coefficient shaping nodes. The shaping node uses the same integer drive and
coefficient laws as the existing Analog Boost owner and calls the canonical
P1A8 lookup for both shape coordinates. The original lookup's two scratch
stores are retained. Optimized and UBSan comparisons each pass 201,332,352
exact memory and register checks across 192 cases with signed controls, cutoff
edges, fractional positions, and both separate and unified tune-address banks.
The existing Analog Boost owners also pass their optimized and UBSan
302,140-case continuous coefficient check, 133,118 receiver words, and
1,089,536 retained stereo vector and history words per build.

`--main-raw511` verifies the separate late MAIN delay in two consecutive
visits through P5C3DE, P5C34A and P5C273. The allocator retains its live
descriptor, calling the original-style linked and aligned owners only at
the appropriate allocation boundaries. The writer and nearest reader use
that descriptor's actual words, including the second bank when assigned.
The writer's final two source prefetch words and the reader's null and active
record updates preserve their original ordering.

Optimized and UBSan checks each match 603,997,056 physical memory and register
words across 576 node boundaries in 96 scenarios. This covers 168 aligned calls,
72 linked calls, 120 active readers, 48 visits with a mirror bank and 6,791
nonzero returned sample words. Tests include retained descriptors, successful
single- and dual-bank allocation, checked allocation failures, and vector
lengths from two to 512 words. Each sequence keeps the original continuation
and outer return frame as the allocator, writer and reader pass control.
One injected missing source-prefetch word preserves the input registers and
existing journal. The prior standalone Raw511 comparison also passes its
537,723,776 original checks and all five native contract suites.

The complete `main-raw511-program` fixture originally reached P5C3DE with
an unresolved output tag because setup had only bound the WORK graph. Direct
original observation confirmed the allocator produced a descriptor with the
same still-tagged output operand. The fixture now runs the shared control and
MAIN census and storage phases, P55196, P551A2, P551AA and P551C2. Both Raw511
ports become physical addresses through the original allocation flow. The
native allocator code and the existing heap seed are unchanged. The first
frontier trace and its invalid-address diagnostic remain in a private receipt.

From one immutable source snapshot, optimized and UBSan runs each pass
4,194,304 exact physical memory checks across the four storage phases and
8,388,608 checks across the joined scheduler, cache and output boundaries.
The two MAIN frames return four voice work visits and eight compiled source
contributions, with 192 nonzero stereo ring words. Both Raw511 channel
descriptors keep their individual identities and advance their write cursors
on the second frame. Earlier runs that encountered a live driver edit are
retained separately from the completed source-stable runs.

Complete MAIN effects, program/event ownership and streaming activation remain
unfinished. Ordinary `Engine::render` still uses approximations.
