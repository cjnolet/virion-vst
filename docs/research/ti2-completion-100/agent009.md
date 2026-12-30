# Agent009: fixed Character graph construction and lifecycle

Actual identity: `/root/agent009_character_lifecycle`. This work starts at
staged consumer tree `c53ad7a28074cbcfeca3e4f569a63bb3f7f51fcc` above main
`86c8168`. It composes Agent005's exact word kernels and DSP Lab's maintained
integer transfers. No firmware, extracted coefficient table or audio is included.

## Original construction and persistent state

The TI2 node constructors execute independently of audio processing:

- First-order constructor P59516 copies two resolved pointers and zeroes two
  history words.
- Ordinary biquad constructor P59690 copies two resolved pointers and zeroes
  four history words.
- Scaled biquad constructor P59712 copies two resolved pointers and zeroes six
  history words, including the preceding b1/b2 coefficient words.
- Gain constructor P5AF4F copies three resolved pointers and writes the signed24
  minimum as its preceding-target sentinel. It does not initialize that history
  to a zero or unity gain.

`FixedGraph::construct` implements this explicit construction boundary for the
fixed selectors 1, 2, 4, 5 and 6. Coefficient replacement between vectors retains
all audio and coefficient histories. The graph owns separate channel histories;
there is no linked or shared stereo filter state.

This establishes the node constructor's effect on dirty storage. It does not
prove that every original program, selector, bypass, resource or sample-rate
change invokes the constructor. The caller must recover and supply that policy.

## Bass Enhancer gain lifecycle

The final gain node is not a stateless multiplication. P5AF5F commits the new
target before its loop and normally interpolates from the preceding target.
Its first accumulator increment retains fractional bits; subsequent increments
use the transferred Y0 word. Every sample uses the original nearest-even signed24
multiplication transfer. DSP Lab supplies the floor and nearest-even transfers;
the Character adapter owns the original target, sentinel and vector schedule.

The constructor sentinel causes a fresh vector to use its target immediately.
Near-unity preceding and new targets take the original in-place bypass branch.
Other near-unity cases still execute the original multiply path. The threshold,
rounding, target commit and sentinel behavior are checked against the authentic
original instruction program, without fitted gain or a guessed ramp time.

## Runtime interface

`ti2_character_graph.hpp` exposes:

- `FixedGraph::construct(selector, coefficientRows, gainWord)` for a newly
  constructed original graph.
- `coefficients(rows, gainWord)` for an update between vectors without clearing
  histories.
- `beginVector(frames, gainShift)` with the caller's explicit original vector
  size and gain shift, followed by `step(WordStereo)`.
- Read-only history and vector-position access for qualification.

Rows use the original Y38..Y3C order. A first-order row uses its first three
words. Agent008's private bank `profile(selector)->sections` and `gain` can be
passed directly. Coefficients are copied and remain immutable during a vector.
Validated vectors are even lengths 2 through 128, with explicit gain shifts 0
through 8. No host callback size, 64-sample cadence, milliseconds, sample-rate
conversion or float bus scale is inferred. Unsupported configuration and invalid
sample words are rejected. Updates and reconstruction during an active vector
are rejected without changing histories.

The implementation streams the original vector's algebraic output without
lookahead, buffering, allocation or added latency. Copying a partially consumed
graph forks its coefficient, gain, history and vector-edge position. That is a
native ownership contract; the original instruction checker compares complete
vector outputs and endpoint histories, not instruction-cycle observations of a
partially executed graph.

## Original and native checks

`character_graph_check.cpp` loads the user's original internal/program images
into the OsTIrus DSP interpreter. Each of three separately recorded cohorts
passes:

- 1,024 actual constructor executions and 5,632 written descriptor/history words,
  plus the original pointer-advance assertions.
- 4,096 gain vectors and 175,268 output words, including sentinel, random prior
  targets, signed rails, near-unity alias/nonalias paths, sizes and shifts.
- 4,480 complete fixed-profile vectors, 381,980 stereo output words and 123,648
  endpoint history words. This exercises successive vectors, retained state,
  changing coefficients, channel independence and the exact gain stage.

The first cohort uses synthetic coefficient controls. Two further cohorts use
Agent008's independently generated actual 44.1 and 48 kHz private coefficient
banks for half of each graph cohort; the other half remains the changing-control
positive check. The constructor/gain controls are repeated across those runs;
they are not represented as three times as many distinct initial cases. Both
banks remain private. The accepted component runs initialize their one DSP MMU
backing map. This is separate from full-instrument audio's two-MMU gate.

Native O2 and UBSan checks pass for construction, exact directed gain transitions,
mid-vector copy continuation, coefficient/invalid-input guards, explicit
reconstruction, independent channels and zero allocations. Temporary binaries,
coefficient fixtures and workspaces are removed.

The initial local trace recipe retained the prior agent's report path and failed
before comparisons; the corrected diagnostic passed arithmetic but used the
sandbox's memory fallback. Neither is promoted to the accepted MMU-qualified
cohort. Their limited evidence and the accepted commands/hashes remain private.

## Remaining integration

This delivers the fixed-profile original-word graph and construction boundary.
It does not close the normal effects-bus admission, float ingress/output bridge,
original graph rebuild/reuse policy, actual vector clock, live selector timing,
whole-chain audio fidelity, dependency publication or MPC/host qualification.
No existing Engine, effects, Patch, schema, UI or Makefile is changed. No generic
filter/ramp is copied into Virion. No commit, push, installation, device contact
or restart occurs.
