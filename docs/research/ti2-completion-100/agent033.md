# Agent033 — original admission, event time and work traversal

Actual investigator `/root/agent033_voice_admission_events`, exclusive slot-b,
staged baseline tree `5e1c09102658b3214ad32ff23e2a99754d996786`.
New specialized headers, original checker and native lifecycle test only.
No Engine, DSP, Patch, effects, schema, build or shared DSP changes.
Single internal voices; Multi and external audio excluded.

This is a **component completion and bounded lifecycle composition**, not
completion of automatic original audible rendering. The raw-MIDI owner now
automatically chooses physical storage, constructs saved work metadata,
orders active work, performs release transitions and produces graph partition
visits. Real graph/source initialization and background profiling remain
mandatory backend dependencies. No test double is enabled as production DSP.

## Recovered and executed original behavior

`ti2_voice_admission.hpp` implements P546A7's three-way placement decision from
actual original words: immediate graph insertion, delayed graph insertion,
or pending background work. The decision uses program state, original load,
request timestamp, service epoch, adaptive span, pending count, graph cost,
busy/background/reconstruction words and original ring position. It introduces
no host CPU estimate, inferred voice limit or sample-based release deadline.

P5588B increments X55865 by **one Q16 tick** per genuine global service,
before timestamped MIDI draining. It does not add the host block size or
adaptive span. P546B1 computes signed24(request time minus epoch)/1024;
the stored Y34 is truncated, while branch calculations retain accumulator
fractions. The delayed path clamps its stored elapsed value to1023 and adds
the original base ring, reducing once by1536. Pending X1F89 stores the request
**timestamp**, not a ring position.

P55895 event readiness retains the accumulator fraction through ASR/SUB. A
timestamp one unit beyond lookahead*1024 must defer, even if integer division
would give the same frame count. Positive X482BE or nonzero X482BF also defers
the group. P558CF preserves a future request timestamp; old/equal timestamps
become epoch minus one Q16 tick. These helpers consume actual original time;
they do not declare host sample zero to be an original service boundary.

P544EE's work-stealing scan follows the actual global saved+6 chain and skips
state010000. It initially selects by state plus executing-part priority,
retaining later ties. Encountering the first activity strictly between0 and
100000 switches the **rest of the scan** permanently to minimum nonnegative
activity, again retaining later ties. This is not a conventional oldest,
quietest, released-first or native16-slot allocator. The component returns the
selected original identity; the incomplete retirement path is not substituted.

P54464 forms activity from the saved fade times graph peak, making it negative
when its full product magnitude grew beyond the previous magnitude. The
retirement gate tests signed activity first: nonnegative activity below the
original threshold retires; negative activity does not. A note-off, fade zero
or native quietness never independently retires work here.

P544BD circular insertion and P54790 delayed-anchor restoration determine
visit order. Three immediate admissions A/B/C visit **B,A,C** through the
anchor's next link. Delayed insertion preserves the previous anchor. Treating
this as FIFO or reverse FIFO changes original work order.

P546F5/P54770 graph-cost updates retain cost/8's fraction in the first add,
then use the truncated B-to-Y0 transfer in the following coefficient MAC.
The coefficient is explicit original X548D5; it is not guessed.

P53419's physical scan high-water update is reproduced independently of the
55-slot first-free scan. Admission at address50 deliberately does not advance
the high-water count; actual startup count/address remain required inputs.

P5CCDB is a16-word resource cycle through X5CCEB..5CCFA, not an invented PRNG.
P52F8A separately uses Xpart0F when nonzero, otherwise cycles X48490..4849F
through Y4848F. Its caller stores the result in Yphysical2E; no pitch
interpretation is asserted. Both resources/cursors remain private explicit
startup inputs. No extracted resource words are in maintained source.

## Automatic fresh-singleton composition

`ti2_singleton_event_owner.hpp` consumes actual MIDI note-on, note-off and
controller bytes on an explicit channel, with timestamps supplied by original
event transport. Its caller selects the actual generic fresh-singleton cohort
through original program capability checks, never through preset names.
Startup requires original part identity, scan metadata, resource words/cursors,
Y17, X548D5, adaptive profile and budget. Native storage capacity is explicit
and distinct from the original physical55 pool and two-DSP Single assignment.

For immediate/delayed notes it creates physical metadata and saved21 work,
passes trigger010000, updates graph-cost accounting and links the native
association in original circular order. `visitProgram` advances the original
1536-word ring, runs saved dispatch/release marking, calls real graph rebuild
when required and generates every exact vector partition/source offset from
`ti2_voice_vector_context.hpp`. No external per-visit arming setter is needed.
Its original-kernel visitor can feed the existing word-bus consumer directly.

Release service order is now located: P53840 calls P5586E event draining before
P5630A. Inside P5630A, P5632C/P5632E precede P56330's P53632 release scan;
P523CD/P530B6 and the later physical/control services follow. P53632 invokes
P53045 phase-history caching **before** P5650F changes saved release state.
The runtime exposes these ordered hooks and uses agent031's exact physical
FF-to-FE and saved-work release transitions.

The backend must supply `preparePhysical` (P5305F), `initializeFresh`
(P52F8A/P564CB), `cacheReleasePhase` (P53045), original live controller mapping,
global physical services and actual P548EA admission-budget production,
P54400 graph construction, and real graph/source/AMP/matrix visits. Its
capability check must reject production use until these dependencies exist.
Unsupported kernels, program/profile, pending placement, graph topology and
retirement have explicit statuses. Callback failures stop processing; no
floating voice or silent graph is substituted. This is not Engine-wired yet.

Pending promotion P54714, overdue random-time correction P5474D, full P548EA
profiling/smoothing, actual graph-resource allocation and original retirement
side effects remain incomplete. The recovered stealing selector does not
license an inferred transition when these owners are absent. Dynamic profile
changes outside the declared startup profile are rejected. No automatic
full-patch sonic parity, two-DSP boot, readback or audio observer is claimed.

## Validation and retained evidence

Original interpreter checker, seed330033, final successful **one-MMU mapping**:

* 65,536 admission decisions:4552 immediate,11617 delayed,49367 pending;
* 65,536 activity, event-clock and graph-cost cases each;
* 8192 global-chain stealing scans;
* 56,320 mixed immediate/delayed circular insertions;
* 4096 resource-cycle and physical high-water cases each.

All tested words/decisions match actual original instructions. Inputs include
signed24 timestamp wrapping, full/empty chains, last physical slot, fractional
costs, retained request-time fractions and arbitrary authored resource tables.
No private original table data is needed by the instruction checker.

Native O2 warnings-as-errors and UBSan pass raw MIDI/channel routing, actual
saved release markers, pedal-up ordering, source-phase callback order, circular
visits, delayed insertion, partition production, missing kernels, storage
exhaustion and explicit pending/retirement rejection. The native graph backend
is an **authored control-flow double**, not original oscillator/filter audio.
Upstream emulator headers emit87 existing warnings; owned native code is clean.

Retained failures include an invalid positive800000 test input, a retirement
control that incorrectly expected negative activity to retire, the first-add
cost fraction, the one-unit timestamp-lookahead boundary, and sandbox MMU
fallback. Final mapped execution supersedes the fallback. Failure recipes and
scalar evidence, compiler commands/hashes, source/input hashes and reproducible
runner are in root `private/ti2-completion-100/agent033/`. Firmware SHA256:
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
DSP Lab pin:`69f0dfbd2f60086074c1f6837e28a5ae7e06eb76`.

DSP Lab `audio_workspace()` owns every compiler output and removes scratch on
success/failure. Final recorded temporary outputs are verified absent. No
audio, firmware, extracted resource table, installation, device action, commit,
push or child investigator is included.
