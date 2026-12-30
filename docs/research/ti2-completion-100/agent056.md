# Agent056: original full pitch range and ring shape normalization

Actual investigator `/root/agent056_primary_pitch_range`, exclusive slot-b,
staged baseline `9710791fb596dca620aaeb5a5822df35e2ca4c57`. This replaces
the former artificial upper-pitch rejection with literal P8F5 behavior and
corrects the ring shape-coefficient producer exposed by the expanded raw-control
continuation. No Engine, effects, state/schema, dependency or default profile
is changed. The source vector algorithms and resource guards are preserved.

## Actual P8F5 behavior

P8F5 clamps the complete A accumulator only below `$C000`, preserving the
fraction above that lower boundary. It derives B with the original NEG/ADD/ASL6
operations. The following TLT tests **N xor V**; ASL6 sets V when bits55..49
are not uniform before the shift. The helper preserves the wrapped56-bit
accumulator and that exact condition, including extreme cases where a wrapped
positive B is cleared or a wrapped negative B is retained.

For A above `$4E2D0`, P901 returns through the original RTS before the store
to Y46A4F. It does not reject, cap A at that threshold, or publish a replacement
threshold. Lower pitches publish `$4E2D0`. Both first and second oscillator
producer calls now retain the actual shared/dirty value in the high branch.
This removes agent053's Fine0..7 continuation restriction through implementation
of the original branch, without weakening a numerical gate or source guard.

## Ring working mix and retained authored mix

Full raw33 mix changes combined with ring processing exposed a separate omitted
frontend branch. P7D0..7D8 and P806..80E first store the actual authored mix to
XB1B/YB1A, then use `$200000` as the working shape mix when ring is active
outside Split. The original scratch values must remain authored values. The
frontend now performs that literal selection for both source shapes. Earlier052
cohorts fixed the authored mix at `$200000`, where this distinction was null.
The newly retained failing case demonstrates the affected nonneutral mix.

## Qualification

`research/check_primary_pitch_range.py` authenticates/extracts the existing
private control resources, uses pinned DSP Lab
`69f0dfbd2f60086074c1f6837e28a5ae7e06eb76`, and runs separate original and
native optimized/UBSan cohorts. Each optimized and UBSan original run compares
**117,506,048 values exactly**, including full56-bit A/B comparisons:

- 262,144 P8F5 calls compare A, B and the retained Y46A4F word:786,432
comparisons,125,351 high-retention cases and120,402 low clamps. Fractional
boundaries, accumulator extrema and the ASL overflow counterexample are included.
- The unchanged ordinary saw/spectral default compares9,404,416 words.
- Four separate16,384-vector receiver continuations compare21,266,432 words
each: the preserved053 bounded cohort, the original high-fine counterexample,
full coarse/fine/key-follow ranges, and full ranges with actual mix changes,
internal FM selectors685/6A0/6AA, sync and ring.
- Preserved052 coupled-prefix and raw coupled/ordinary source regressions
compare9,404,416,6,422,528 and6,422,528 words respectively.

The full-range cohorts execute all128 authored coarse, fine and key-follow
values plus fractions and explicit edges through `$7FFFFF`, actual physical
note words0..127, all64 ordinary waveform descriptors, live saw/pulse/spectral
changes and64/128/256/512-word spans. The complete uncoupled pitch cohort has
16,050 nonzero vectors and334 null vectors; all are retained and compared.
All16,384 coupled/full-pitch vectors are nonzero. No output fitting, alignment,
normalization, approximate oscillator or captured-vector replay is used.

All eight native suites pass both O2 and UBSan. The new test covers lower and
upper fractional boundaries, first/second high/low combinations, dirty and
shared threshold retention, ASL6 overflow, authored-versus-working ring mix,
and1,024 allocation-tracked mixed iterations with zero allocations. Existing
canonical source rollback and missing-resource tests pass unchanged. Every
original process has genuine MMU setup and empty stderr diagnostics.
The [public receipt](../../validation/ti2-completion-100-agent056.json) records
source/resource/library hashes and separate cohort results.

## Failures, limits and cleanup

The new isolated helper initially omitted ASL overflow from TLT; the full56-bit
maximum exposed that mistake before integration. The expanded ring cohort
exposed the pre-existing working-mix omission. A native test fixture initially
wrote a Y key-follow cell instead of the X coarse cell; its correction preserves
the asserted behavior. All three failures and their recipes remain private.

This qualifies original P8F5, the repaired ring shape producer and the declared
ordinary/coupled source continuations. Alternate quality, internal-noise FM6BC,
advanced models, OSC3, complete matrix/resource/transport ownership, automatic
normal playback, full preset audio equivalence and hardware cost remain outside
these component results. Full source resource guards are still active.

All owned temporary seeds, private resources, executables and raw disassembly
were removed after retaining scalar/provenance receipts and reproduction
recipes under root campaign `private/ti2-completion-100/agent056/`. No audio
was generated, and no commit, push, plugin install or device action occurred.
