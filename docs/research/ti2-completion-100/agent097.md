# Canonical source initialization

`ti2_canonical_source_voice_init.hpp` composes the actual P564CB initializer
against the executing canonical DSP bank. It consumes the genuine X/Y0 part,
X/Y2 physical/expanded pointers, L3 pitch/normalized velocity, shared RNG,
physical peer, trigger and previous-note cells. It implements the three
physical LFO initializers, source-zero publication, original pitch and phase
initialization, expanded excitation, amplitude velocity, filter-control history,
saturation history, four envelope descriptor starts and two shared part LFO
initializers. The final physical pointer store and returned R1/R5/N5/Y1/Y0
follow the original chain. The existing note owner separately supplies the
actual phase-cache and physical/work allocation phase.

The clock dependency [P56119](agent097-clock.md) is separately implemented and
can be called through the same structural owner. None of these operations
executes a DSP emulator or firmware instruction decoder in native processing.

## Current resource and state ownership

LFO callbacks receive views that read each addressed sine, exponential,
inverse, custom-record and custom-atlas word from the current canonical epoch.
They neither copy a decoded vector during processing nor retain an immutable
curve snapshot. Pitch/noise lookup adapters similarly reuse the existing exact
kernel with current reads. Missing data rejects the whole transaction. Original
interpolation scratch is published at its actual address.

The common decoded-resource LFO API remains available through the same
arithmetic body. Original ASL16 transfers now wrap the56-bit accumulator before
word saturation, including damaged live curve values outside the loader's
ordinary positive coefficient range. Existing decoded LFO cohorts pass with
their original inputs and thresholds. The four-cell shared noise helper can
also return its actual extended accumulator; its stored A1 and full A differ
when extension bits survive the original NOT operation.

Initializer custom waves read their record selector from actual Y(R4+1).
At this boundary R4 is the part/lane base, so that selector is distinct from
the descriptor flags used by the isolated service API. The final amplitude
velocity helper restores L3 before filter-velocity initialization and, on a
positive trigger, stores the actual Y17 gain word at expanded2A. The complete
uncut original test verifies these joins.

`VoiceOwner<Matrix>` is an allocation-free value policy when its Matrix and
Read policies have the same property. Matrix is the actual C79-only service:

```
bool operator()(unsigned part, unsigned partY, unsigned physical,
                unsigned expanded, const Read&, Journal&, Context&);
```

It runs only when actual X(part+B2) is nonzero, in the same provisional journal.
It must execute the six dynamic source callbacks and original expanded-source
publication, preserving actual scratch/context effects. P37B's two per-LFO
notifications are a separate service and must not run here. The default policy
rejects an enabled matrix gate. Investigator099 owns the concrete canonical
provider, with investigator098 composing it into ordinary playback. The source
owner returns actual matrix-mutated R3/R6 context rather than fabricating their
values; its later own helpers preserve them.

The current source entry requires actual M0/M1/M5 with linear low16 bitsFFFF,
matching the qualified note initializer contexts. M6 is retained. Unknown
modifier contexts, changed53104/50C42/50B3C code epochs, missing memory and journal
capacity failures reject atomically. The authenticated original code epochs at
those three entries are RTS. Entry R5/N5 need not be invented: actual helper
stores overwrite them before their final returned values are used.

## Qualification and limits

The full P564CB original execution is uncut. Its4,096 scenarios compare
6,644,839 words/registers per optimized and sanitized build, with all seven LFO
waveforms, all three physical lanes, both shared lanes, trigger signs,
clock/envelope/shared modes, paired physical phase copies, part types0/1/2,
prototype/internal/external part storage, pitch/noise/velocity/filter/envelope
joins and mutable exponential words. It compares actual R0/R1/R4/R5/N5/R3/R6
and final Y1/Y0, including nonzero per-LFO matrix-target flags that must not
trigger the absent P37B call. Its C79 dynamic dispatch gate is zero; enabled
C79 qualification belongs to the concrete099 provider integration.

A separate12,288-scenario physical/shared LFO cohort compares18,313,216 exact
words/registers per build, including mutable signed24 exponential words and
all seven callbacks. Native checks verify zero processing allocations,
staged-only publication, missing-context/resource/capacity rollback, matrix
policy rollback and independent copies. Existing decoded LFO, pitch/excitation,
source/noise/envelope initializer and source-service cohorts pass unchanged.

Retained failures include a declaration error, an incomplete initial velocity
helper slice that omitted its later L3 restoration, and an invalid random custom
selector that made the original reference read outside canonical memory. The
corrected valid-address cohort explicitly supplies the original part selector;
it does not clamp, wrap or replace it. Original instruction traces and failure
receipts remain private. Reports distinguish these component results from
ordinary MIDI rendering, complete preset parity, ARM/MPC performance and
hardware acceptance, which remain campaign integration work.

DSP Lab owns and removes all compiler workspaces. Firmware, tables, original
runtime words and decoded instructions stay private; maintained source and
scalar provenance are the public artifacts.
