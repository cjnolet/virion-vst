# Native selected LFO/input/load/pulse timing service

`ti2_canonical_selected_lfo_timing.hpp` implements P25D's actual live indirect
call and21 concrete entries around4F1DC. The closure includes all eleven
current4693E..46948 routing-table targets: selected LFO curves, selected-part
input gates, actual input/ring/patched buffers, absolute level scans and clip
countdowns, mixed signed/unsigned phase shaping, external-input shaping and
transport pulse curves. Decay/load observation and the4F33B selector are also
native. A missing or unknown actual target rejects; it never becomes an RTS.

`process(Entry, Registers&, Read, ProgramRead, Writes&) noexcept` reads current
curve/part/phase/input words, current vector source instructions and patched
buffer operands. It publishes original reload words, vector patches and Timer0
post-write control state in the shared physical journal. The fixed4F175 BSET
writes latched TOF/TCF bits back as ones, clearing them; publishing its raw bus
command as RAM was wrong. The journal now contains the actual physical result,
so callers must not reapply that word as another hardware write command.
Bit0 enable state is retained. This implements the fixed control write, not
elapsed timer counters, prescalers, pin events or interrupt scheduling.

Other recovered ordering matters: a clipped input measurement falls through
its returned positive TST condition into the countdown during the same visit;
load observation falls through into4F33B; pulse ASL24 uses signed N xor V,
implemented through the maintained DSP Lab condition primitive. These behaviors
are checked directly, with no gain, timing or threshold fitting.

All outputs commit atomically. Missing code/RAM/I-O, invalid state/address,
unsupported target/addressing or capacity failure preserve registers and the
journal. Processing allocates nothing, performs no host I/O and advances no
fabricated clock. Actual ordinary arithmetic and represented entry State are
required. Full copied status and returned stack state remain caller-owned.

The maintained checker is `research/check_canonical_selected_lfo_timing.py`.
Its1,008 scenes and3,024 retained visits use independent original/native physical
RAM, all represented registers and current Timer0 control readback. It covers
all21 explicit entries, every actual table target, stock curves, patched input
operands, linear/multiple-mask addressing, both part regions, signed endpoints,
quiet/clipped input, countdown history, transport and nontransport. Optimized
and ASan/UBSan runs each pass3,170,978,496 exact checks with zero error, including
4,599 vector writes,2,254 Timer0 writes and1,690 actual transport-body visits.
Native contracts add pending code/control forwarding, latched flags, repeated
writes, same-visit clipping, a pulse overflow literal, load-selector fallthrough,
late missing-sample/capacity rollback and zero allocations.

The rejected plain-RAM peripheral hypothesis, incorrect synthetic Y keys,
missed load fallthrough and pulse condition failure remain retained receipts,
with reversible changes. The original cohort and exact acceptance threshold
were not relaxed. The initial448-scene result remains separate from the later
21-entry expansion. See the [scalar receipt](../validation/ti2-native-selected-lfo-timing.json).

This is a callable native owner. It does not activate ordinary canonical
streaming or complete all-fallback removal. Complete timer/CPU epochs,
interrupts, arbitrary code targets, complete presets, wrappers/hardware and CPU
performance remain separate requirements. Private originals are preserved;
disposable workspaces and superseded prototypes were removed.
