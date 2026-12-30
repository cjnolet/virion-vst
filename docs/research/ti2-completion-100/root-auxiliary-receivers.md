# Bare auxiliary receiver callbacks

`ti2_auxiliary_receivers.hpp` implements 79 original bare callback bodies for
cold-default replay and subsequent canonical control composition. Its `Input`
contains the actual callback address, independent X/Y part bases, value-cell
R2, signed24 A1 and Y0. Entry A has a zero fractional part and sign extension.
It accepts on-chip prototypes and external retained parts. This is a raw
callback boundary; CB4 working ingress and matrix base replacement remain
separate. Callers must invoke the correct dispatcher first.

The callbacks include shared no-op bodies, authored controller stores and their
actual bulk return-frame escape, EQ controls, bend ranges, additional source
and filter modulation depths, Unison selection, user-pattern dirty latches,
and modern Chorus/Character/Filter Bank/Tape/distortion controls. Modern stores
reuse the original program-context owner for loaded and detached descriptors;
signed offsets retain 24-bit address addition. Filter type and routing changes
clear only matching physical owners' original expanded history cells, including
serial6 first-filter tails and separate second-filter histories. Private live
lookup neighborhoods are read from canonical memory through DSP Lab's exact
signed24 interpolation primitive; interpolations publish actual Y4847A.

Keyfollow callbacks retain the literal twice-count scan, including matching owners
beyond the nominal physical count. They require every actually read bank word.

`process(input, read, journal)` uses the existing 8192-entry DSP Lab journal.
Unknown callbacks, missing required words, invalid addresses and capacity
failure preserve the incoming journal. Actual stores can initialize absent
words. There are no allocations, retained readers, I/O or added sample latency.
An original zero-count DO in the filter-history reset is outside the qualified
one-to-55 physical-slot contract; unchanged-selector paths require no count.
The excluded Input Follower's control setup is included for actual disabled
startup; this adds no external-input audio processor.

The [root validation record](../../validation/ti2-completion-100-auxiliary-receivers.json)
passes 161,792 scenarios and 111,892,287 exact canonical word comparisons in
both optimized and sanitized builds. It covers independent A/Y0 inputs,
fractional/end controls, all79 callbacks, prototype/low/external X/Y banks,
loaded/detached/null program contexts, signed parameter offsets, history-owner
matching and unchanged histories. A native contract cohort verifies sparse
reads, rollback, copies and zero allocations. An initial selector hypothesis
failed because predicated SUB preserves the preceding TST condition codes;
that failure remains in the private evidence and the original cohort passed
unchanged after correction. Firmware, tables and decode artifacts remain
private. Complete table replay, remaining callback families, original note
ownership and the ordinary renderer remain under integration.

The extended cohort also covers literal X/Y controller stores and the original
centered depth laws. Its first P4FC2C/P4FC33 implementation omitted the second
subtraction after P1B4; a retained instruction trace identified the omission.
The corrected implementation passed the same complete cohort in both builds.

Further callbacks preserve the P1B9 immediate MACs and their fractional
accumulator, P1BD endpoint expansion, actual table interpolation and post-lookup
shift before word transfer. Table reads use the current canonical bank and
observe pending writes; no immutable curve snapshot replaces live RAM.

Selector callbacks retain original direct-table selection and zero-selector
repeat behavior. Amplitude helpers preserve the exact P23D signed-word transfer
to B, clearing A0 before the following shifts. A one-word mismatch exposed that
transfer boundary; the instruction trace and rejected result are retained.

The global P52226 callback publishes its literal X48298 control word. The
cohort observes that shared cell for every callback without changing its RNG
draw sequence. This adds control setup only, not external-audio processing.
