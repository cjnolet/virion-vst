# Native supervisor activation dependencies

The canonical program supervisor now implements the original special audio
owner P53E14/P53E34, work-mode transition P543D0, alternate voice scheduler
P5443D, pending activation P54714 and source-buffer ownership P5CC42/P5CC9F
in native C++. No firmware instructions execute in these production helpers.

The E65 special-owner branch copies both actual retained source buffers into
the executing DSP ring, clears their source spans and performs the original
counter update. It consumes canonical geometry and the caller's R/N/M words.
The interleaved prefetch and parallel read/store order are preserved when X
and Y resolve to the same external RAM. In the supported ordinary mode,
hardware DO counts use all24 bits and zero skips the loop; the prefetched
stereo outputs and independently counted source clear still execute. Missing input,
unavailable address or insufficient journal capacity rejects the complete call
without publishing registers or pending stores.

P543D0 handles the actual work-mode changes. Mode one temporarily selects
`min(6,Y2B)` geometry, executes the retained work graph and restores the saved
geometry. Mode two retains its original counter update. The high previous-mode
branch uses the recovered linked allocator P53B71, copies the actual retained
graph words and enters P0F59. Allocation headers, graph roots and continuation
words come from canonical RAM. The implementation creates no substitute
program, work identity, clock or successful empty callback.

The supervisor directly dispatches its already-recovered P54419 work load,
P54426 work save, P5457D retirement and P53DD1 frame notification bodies.
The original comparison uses a rejecting external-call policy for these
visits, so its executed/skipped/last-retired voice scenarios cannot rely on
test-only implementations of those dependencies. Unknown external calls
still reject and roll back the enclosing supervisor visit.

The alternate voice scheduler P5443D now also executes natively, including its
actual retained work count, load/save calls, age-based retirement branch,
ring-position update, work graph, gain history, cost and voice-tail return.
Retirement consumes its actual DO iteration; this branch does not inherit the
ordinary E8E scheduler's budget-based work skip. Empty active sets still take
the original voice-tail path.

P54714 now performs its actual budget calculation, pending-list removal,
timestamp placement, original Y4A/Y4B jitter recurrence, graph-cost update,
active-list insertion and work save. Nonnegative elapsed time skips jitter and
rejoins the same immediate continuation P546F5; the separate delayed-admission
owner starts at P5476A. Every admitted item becomes the active head. The
comparison rejected earlier candidates that confused that branch target and
updated the head only for an empty active list. Those failures remain retained.

P5CC42 scans the actual program list, applies the original count hysteresis and
swaps the two1536-word source spans with the selected owner. Both outgoing and
incoming transfers preserve lookahead reads and parallel read/store order,
including aliases and circular addressing. P5CC9F clears only the selected
owner's metadata. A full swap publishes more than6144 ordered writes; callers
must supply enough journal capacity. Insufficient capacity rejects the visit
atomically rather than truncating a span.

The short immediate mode words are `0x10000`, `0x20000` and `0x40000`.
An initial implementation decoded them as integer1/2/4; the original-execution
comparison rejected that implementation. The correction and failure remain in
the private validation receipts. The separate long immediate geometry value6
retains its integer representation.

Run the retained original comparisons with the pinned DSP Lab dependency and
matching provenance-verified interpreter archives:

```sh
python research/check_canonical_program_supervisor.py --force-interpreter \
  --special-audio --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/provenance-verified-interpreter-build \
  --output /private/fresh-special-audio.json
```

Omit `--special-audio` for the supervisor/work-transition/pending-to-work cohort.
Use `--buffer-owner` for source-buffer ownership. Add `--ubsan` for
undefined-behavior checks. Genuine MMU mapping is required; a sandbox
`shm_open` failure does not qualify as an arithmetic comparison. The native
contracts also check capacity/missing-word rollback and allocation-free calls.

The [quality/profile and retained-program tail follow-up](ti2-native-retained-tail.md)
adds P545FE through P5385F, actual extra-work allocation/initialization and native
P541FE/P56006 bindings with caller context. The
[program-cleanup follow-up](ti2-native-program-cleanup.md) adds P542B8 and its
native CPU dependencies. Complete cache/cleanup publication and event ownership
remain open.

This closes concrete activation dependencies, not ordinary streaming
activation. Remaining DE0/main-loop services and program lifecycle
call contexts, retained MIDI/event ownership, remaining selected modern graph bodies
and frontend coverage are still incomplete. Ordinary `Engine::render` still
contains approximations. Envelope3/4, original post-effects Patch Volume and
all frontend controls cannot be declared native from these helpers alone.

The register carrier does not include full SR or hardware stack state. These
helpers qualify ordinary arithmetic mode with SR_SC clear; they do not invent
SC-set loop behavior, peripheral time or missing lifecycle return-stack words.

The original comparisons use declared entry fixtures, including an explicitly
synthetic signed56 geometry fixture for the SUB condition's N-xor-V behavior.
Native and original RAM evolve independently within each complete compared
call. The joined E8E cohort includes pending admission followed by actual work
load, linked graph allocation, empty-graph execution, save and cost return.
It does not qualify retention across ordinary render callbacks or whole-preset
playback. Original SP/SC, LA/LC and pending interrupts are checked at the
declared return or DE0 stop before its first tail call.

Final component comparisons and retained failures are indexed in
[the validation receipt](../validation/ti2-native-supervisor-activation.json).
