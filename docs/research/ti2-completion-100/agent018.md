# Agent018: adaptive graph span and ordered musical-clock composition

Actual investigator `/root/agent018_clock_scheduler`; exclusive slot-b baseline
staged tree `78faec77619685fad41645e0632766b1ad5adb7a`, HEAD `86c8168`.
Only the new graph/clock header, original component checker, native test,
scalar receipt and this report are owned here. Engine, Patch, effects,
Virion.cpp, schema and DSP Lab remain unchanged.

`ti2_graph_clock.hpp` recovers the P54A7B/P54AB6 adaptive graph-span profile,
P54AE2 deferred span growth/cooldown and P54B1E graph-dependent clock target.
It composes agent013's phase/pulse producer with the retained scale update,
intervening graph-load events and end-of-service graph aging. There is no
allocation, guessed BPM/PPQ, host transport reset, or fixed1023 scale.

The original coordinate is **Q16 graph load**, not a native CPU percentage.
P54A35 caches this coordinate. The first threshold entry is a no-op at zero;
positive load through18 selects exponent6, through29 exponent7, through40
exponent8, then exponent9. Their spans are64/128/256/512. The intermediate
ordinate change at11 shares exponent6. P54AB6 always records the current
owner count when actually dispatched. If the prior count is zero or X545FD
is nonzero, it directly installs the selected span without clearing retained
requested/cooldown/history words. Otherwise it records the request: decreases
happen immediately and clear X54143/4; increases set X54144=-65536 only when
that word was zero. Equality preserves the cooldown.

P54AE2 is called by P54149 at P53855, once at the end of the global64-frame
service identified by agent007. A positive cooldown counts down each service;
on reaching zero, achieved>=requested clears X54143 and returns. Otherwise,
or for a negative cooldown, nonzero X548D8 blocks growth. When unblocked the
span doubles, exponent/achieved increase, X54143 becomes1 and cooldown becomes
**oldSpan/64**. A busy graph at the final positive cooldown leaves cooldown0;
subsequent aging calls return until another load event requests growth. This
retained-state detail is covered by native and original tests.

P54B1E uses the current Q16 load minus its16-unit origin, clamps the negative
part, shifts left twice and transfers the saturated ordinate. Its combined
fractional MAC/MACR interpolates target192..1536 with original final rounding.
The target is at least twice the current graph span and becomes1536 while
X54144 is nonzero. This target is recomputed by P54A45 on load-coordinate
changes; graph aging alone does not recompute it. P53842 produces the current
musical clock, P53846 slews the scale using the *old* target/span, intervening
P548EA load work may change those graph words, then P53855 ages the graph.
The new service composition preserves that ordering and allows intervening
consumers to clear the independently owned primary reset.

The graph span is distinct from Y28/29=64/6 and the per-part subdivision in
`ti2_control_cadence.hpp`. P543E2..P543FE temporarily replaces Y2A/B for a
separate graph operation and restores it. No absolute native frame-zero phase,
host callback alignment, or MIDI-clock/transport lifecycle is inferred.

Validation passes **865,592** original word equalities:767,288 randomized
scheduler words and98,304 words in an8192-service ordered sequence. Seed is
0x54AB6. The oracle executes original P54AB6, P54AE2, P54B1E and agent013's
phase/pulse/scale instructions using OsTIrus's actual interpreter; random
initial snapshots are constrained to the normal64..512-frame graph domain.
It supplies the five authentic load-table ordinates explicitly rather than
executing unrelated voice-quality table dispatchers. The ordered cohort
changes Q16 load every17 services and exercises busy/null graph transitions.
Native O2/warnings-as-errors and UBSan checks pass profile boundaries,
zero-load no-op, growth cooldown, service order and atomic composition rejection.

This is one successfully mapped component interpreter, not booted two-DSP
full audio, program readback, JIT retirement tracing or a hardware result.
Firmware SHA256 remains
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
Private receipts retain the exact reproducible compiler/interpreter commands,
logs and hashes; public receipt retains only scalar evidence and provenance.
All completed DSP Lab workspaces were removed. An initial one-second command
timeout left an owned native binary, positively identified and removed after
the complete passing reruns; its failure recipe is retained privately.

Integration is **conditional and unfinished**. The new composition is usable
at authentic global-service boundaries with authentic graph-load events and
retained startup state. It does not invent a load source. X548D4's actual load
meter and its X548CE/CF/D0/D1/D2 smoothing and task-queue inputs at P548EA onward
remain unimplemented. Nor does it assert boot ownership for owner-count,
X545FD rebuilding, X548D8 busy, primary latch or external clock events. A native
host CPU measurement is not authenticated as this load coordinate. Consequently
this work closes the downstream scheduler arithmetic/order, not the entire
native musical-clock admission or Smooth Quantise feature. Root must integrate
only under proved producer ownership or retain this as a bounded component.


## Half-way target correction from agent041

The earlier frozen randomized cohort did not expose every exact half-way
coordinate with an unclamped target. At load `0x104000` and span64, original
P54B1E returns202; the earlier half-up helper returned203. At `0x10C000`, the
original returns224. The helper now uses DSP Lab's explicit ties-to-even
transfer, preserving the complete combined accumulator before rounding.

The original checker retains its earlier random/ordered cohorts and adds96
guaranteed half-way coordinates. The corrected helper and all original state
comparisons pass with a successful MMU mapping; native O2 and UBSan pass the
two explicit rounding directions. The old receipt remains the evidence for
its frozen cohort, rather than a universal qualification.
