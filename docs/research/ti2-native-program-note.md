# Native TI2 program-note bodies and MIDI routing

`ti2_canonical_program_note.hpp` supplies native 547DA/5483D frontends and
547E5/5483F work-record bodies. The canonical MIDI router owns both program-note
targets internally alongside its existing native 53337/53548 part notes. An
accepting external policy cannot replace these targets, including after failure.
The subsequent [native controller join](ti2-native-midi-controller-routing.md)
also owns the standard controller/program/protocol handlers; other indirect
targets retain explicit policies. Ordinary streaming and complete
synthesis/effect fallback removal remain incomplete.

## Processing and ownership

The onset frontend preserves actual program inhibition, the 54136/48293 mask,
selected-program identity, backlog thresholds and the original queued/immediate
branch order. Queued on/off messages retain their actual 123456/123457 tags,
32-word strides, pitch/velocity/timestamp words and native 53DAB publication.
Queued onset invokes real activation; no successful activation callback is
invented.

Poly onset retains the actual arithmetic right shift of 55C5C and creates N+1
work records through the maintained allocator/preparation/admission owners.
Every creation uses the original existing 1F38 bank; no absent context load is
inserted. Mono onset loads, saves and follows the actual linked work records.
It allocates a real three-word retained node where required, preserves previous
pitch/velocity and updates the real type and retrigger fields.

The original 5483B stores B to program+39 even though A was incremented.
The native body deliberately preserves that observed store. Release scans
actual pitch/type chains, distinguishes 55C62's zero/positive/negative paths,
updates release velocity and counters, and preserves the original return after
the first nonmatching follower of a released group. Mono release restores the
preceding retained pitch/velocity through the work chain or unlinks the actual
retained node, then releases its real allocation.

The caller owns actual canonical RAM, the ordered journal, registers and
transmit-control state. Results and all provisional writes publish together.
Missing words, unsupported addressing, invalid inputs, loop budgets and journal
capacity fail atomically. The native algorithm allocates no host memory. The
finite default journal is an explicit admission limit; it never causes a
successful substitute or synthesized silent note. Native contracts include a
32-record creation and complete rollback of an oversized 128-record request.

The existing `Engine::processTI2CanonicalMidi` endpoint exercises this join
using actual caller-owned state. State appends program-note totals without
replacing the part-note context observations. It does not manufacture a serial
interrupt, startup state, CPU/peripheral epoch or ordinary rendering activation.

## Original comparison scope

The direct body cohort executes 576 scenes and 1,728 retained visits against
authenticated, unmodified FORCE_INTERPRETER/MMU firmware. All 1,811,985,984
represented memory/register checks match exactly, together with per-visit owner
counts: 2,019 creation visits, 465 retargets, 114 releases, 360 restores,
120 retained removals, 123 retained allocations, 24 original odd-B stores,
6 queued onsets and 117 queued releases. The additional 64 scenes preserve
all previous scenes and exercise negative/fractional counts and larger work
batches. Maximum provisional writes are 2,468 in this cohort.

The MIDI cohort preserves the 512 part-class scenes and adds 512 program-class
scenes. It executes 3,072 retained visits, 1,761 native program-note calls and
216 program work creations, alongside 4,679 part-note calls, 804 physical
allocations/initializations and 84 echoes. All 3,221,310,360 checked values match
exactly. Its part-entry and nested source SSH/LA witnesses retain all three real
caller-context forms. This MIDI cohort has no queued program events; the
separate direct cohort qualifies those queue-producing branches.

The MIDI fixture retains its real caller-owned C2 result publication and rejects
DMA-active routes. Direct CPU comparisons use actual original peripheral
objects, but these are call-boundary/state comparisons, not a complete peripheral
schedule. Real onset DMA parent epochs, serial/timer/IRQ scheduling, deferred
queue consumers, the remaining unbound MIDI handlers, startup/cache/compiler/
voice/output activation and normal source/effect substitutes remain open.
These checks do not qualify full-preset TI2 sound, desktop VST3, ARM/device or
CPU performance.

Retained failures include an initial private compact-immediate scaling error,
a guard-direction error in a native contract, a work-offset assertion that
omitted the allocator's two-word header, and a first MIDI cohort that lacked
required part-note positives after changing every program class. The corrected
implementation and expanded cohorts retain the original controls and exact
comparison thresholds. The initial draft driver omitted private source paths
from its hash inventory; that first run is failure evidence only. Later drivers
freeze the actual candidate paths, and exact reconstruction patches retain the
recorded failed fixture variants.


## Maintained integration checks

The [scalar validation](../validation/ti2-native-program-note.json) records fresh
optimized and sanitizer comparisons of both maintained modules, the actual Engine
MIDI endpoint contracts, affected incoming-note/program-message regressions,
the full 316-target native gate, legacy MIDI ABI compatibility and the actual SDK
host plus compact/full/XPL adapter and preset tests. Disposable build and
reference artifacts are removed. The SDK15 host reports19 passed,0 warnings,
0 failures; the earlier incoming-note SDK13 live-display timing failure remains
retained alongside its same-source replay14. No parameter comparisons were
excluded or relaxed, and these passes do not qualify deterministic live-display
scheduling.
