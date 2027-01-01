# Native quality profiles and retained-program tail

The supervisor now implements P545FE through its actual P5385F continuation
without delegating that segment. It selects the retained program, loads the
real program context, executes the control/voice/audio visits, and performs
the original extra-work and accounting decisions. This is a native C++ CPU
composition; ordinary Engine playback and the complete main loop remain
unfinished.

`ti2_canonical_quality.hpp` supplies the full canonical register contract for
P54A35/P54A39 load handling, P54A59 profile selection, P54AB6/P54B0C graph
span, P54ADB/P54AE2 growth and cooldown, P54B1E target, P56268 maximum work,
P56274 quality, and the oscillator mode/publication/physical-refresh calls
at P4F8BB/P4F8CB/P4F8E2/P4F8F4/P4F90D. Profile rows and code-source words
come from the caller's canonical RAM. Unknown handlers reject; the authenticated
common RTS at P101 remains distinct from an invented successful callback.

The ordinary and alternate oscillator instruction-cell publications read the
actual shared external P/X source words and journal the separate internal P
destinations. No opcodes or resource tables are embedded or executed by these
native helpers. Physical refresh consumes the actual physical count and slot
stride, rather than substituting Virion voice indices.

P5442F clears its 21 work words and performs the genuine linked allocation.
P54667 initializes the original key, velocity and work-mode coordinates and
saves through the existing P54426 body. Its physical branch calls the maintained
P56006 initializer with the original caller SSH/LA and the native receiver bank.
Missing context, unknown selected receivers, stack overflow, late missing words
and journal exhaustion reject without publishing partial results.

P54624 uses the actual ring meter and cost words, selects the original temporary
quality profile, runs the retained work through P5441B/F51/P54426, and restores
the load-dependent profile. P541FE now binds to the maintained program-lifecycle
body. The new comparison qualifies its declared nonphysical stop fixtures;
it does not establish every physical stop/flush path or program cleanup.

The P545FE zero-pointer branch preserves the original TST flags across TEQ.
It publishes the default retained pointer but skips that frame. A candidate
that tested the transferred pointer instead failed the original comparison.
That failure and its correction are retained. Context-aware graph policies
receive the actual retained control/audio call frames; rejecting policy tests
check those return addresses and dependency rollback.

Both native contracts are part of `ti2-completion-test`. Run the original
cohorts with the pinned DSP Lab headers, supplied firmware and matching
provenance-verified interpreter archives:

```sh
python research/check_canonical_program_supervisor.py --quality \
  --force-interpreter --ubsan --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/provenance-verified-interpreter-build \
  --output /private/fresh-quality.json
```

Use `--retained-tail` for the retained tail, extra work, joined physical
initialization and nonphysical program-stop fixtures. The final quality cohort
passes 960 scenarios and 1,006,661,760 exact checks. The retained cohort passes
768 scenarios and 805,329,408 exact checks, including 51 physical initializations,
three reached through the tail, and 26 extra-work executions. It observes zero
native allocations. Both compare physical P/X/Y RAM and all R/N/M, data and
accumulator fields, with original SP/SC, LA/LC and pending-interrupt checks.
They qualify declared ordinary-mode fixtures, not full SR behavior, hardware
timing or preset audio.

The expanded supervisor/helper comparison also passes all 4,864 scenarios and
5,100,419,584 exact checks, including 512 visits through the
[native program-cleanup CPU composition](ti2-native-program-cleanup.md).
Eleven dependent native activation, graph-construction,
voice and FX contracts pass under UBSan. Receipts and retained failures are
indexed in [the validation report](../validation/ti2-native-retained-tail.json).

The staged cache service still needs an executing owner that publishes its
resource/peripheral plans and admits genuine events. Complete cleanup resource/event
ownership, the remaining main-loop input/build/wait services, ordinary Engine activation,
and unresolved frontend controls remain open. No original clock, owner, DMA
completion or successful external service is supplied to bridge those gaps.
The strict complete-mapping gate remains failing.
