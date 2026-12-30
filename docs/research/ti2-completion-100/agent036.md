# Agent036 — original source and control owner

Actual investigator `/root/agent036_source_owner_backend`, exclusive slot-b,
staged baseline tree `1e0a8041c073e7053ec5315130afa7aeae6c34a4`.
Six new owned files only. Engine, Patch, existing effects, schema, wrapper,
build files and shared DSP source are unchanged. This is a recovered component
for the automatic Single backend, not a complete P564CB initializer, original
oscillator renderer or whole-instrument fidelity claim.

## Implemented owner

`ti2_source_owner.hpp` composes the existing integer envelope, LFO and control
kernels into persistent physical source state. Its ordinary P5648D service
executes AMP, FILTER, ENV3, ENV4, LFO1, LFO2, then LFO3 and publishes the actual
seven words Y7..YD. It takes the actual owner partition's Y4856B, not a host
sample clock or native floating envelope/LFO. Matrix callbacks and FILTER
repeat require their separate original branches; nonzero dispatch gates reject
atomically. It never substitutes an approximate source.

The four envelope states have independent original six-word physical storage.
P4F3CF/DC/E8/F4 initialize their descriptor pointers and clear markers for
nonnegative triggers. Only a positive trigger changes level high words: AMP
starts at1000, the other three at0. All four low fractions and48-bit timers
survive. Negative triggers preserve every field. Their part descriptor banks
start at original R1−40,−3A,−34,−2E. The existing `amp_envelope::Descriptors`
resolver is reused with its partR1 coordinate shifted by6 per bank; its
underlying P29B arithmetic is common and independently checked here through
the complete original call chain. P296's separate repeat path is unavailable.

P359/P360/P376 initialize the three deterministic unshared LFOs from actual
part, template, phase, note/keyfollow and jitter inputs. The original shared
control/phase contexts remain caller-owned. Qualified sine, triangle and square
callbacks retain their existing contour/envelope behavior. P376 writes
Yphysical12=F00000 before entering the common initializer, even when a negative
trigger leaves other source state untouched.

LFO3 is not simply another LFO1/2 service. P363 takes its returned A1, adds
`X(part−28) << Y4856B` to the retained Yphysical12 fade in a wide accumulator,
stores the clamped fade, then clears negative gain before the multiplier
transfer. This owner preserves those boundaries and the original doubled
Q23 product. Positive/negative/rail coefficients and histories are checked.

The saved owner's X1F84 release decision drives the four exact pointer changes
from P563EC..3FA. `ControlOwner::beginGraph(saved)` applies this at the original
graph join, once before its partition visits. Applying it before every
partition would repeatedly restart a release descriptor and is incorrect.

`ControlOwner` owns source state, actual part descriptors and prepared note
controls by value. Its initializer composes recovered LFO/envelope initialization
with the real note velocity law; `refresh` preserves source histories and the
note-latched amplitude-velocity word while updating live descriptors/part fields.
`visit` produces sources and original `voice_gain::Controls` from actual Y7/YC,
saved X1F86 fade, and supplied original voice-control/dirty words. There is no
per-visit externally armed Y7/YC or inversion of native floating gain.
The owner still requires actual dispatched controls and descriptor resources:
pending Control Smooth targets are not an audible control snapshot.

## Four-word shared noise initializer

P564CB begins with P4FE89, which calls P922 and stores A1 into Xexpanded+E.
`randomizeFilterSeed` executes that exact four-word shared-noise update, including
parallel move timing, accumulator carry/rotate, wrap and the final bit operation.
It returns the original Y46AC3/XexpandedE word and updates all four supplied
X4C000..3 cells. There is no default seed or standalone PRNG clock.

This is distinct from agent035's P4FE7E phase-cache miss increment. Both use
the same original shared noise state; P4FDF2/P4FE48 also update it. The complete
backend must preserve that shared ownership and service order. A copied local
seed per voice cannot supply the original behavior.

## Qualification

Final maintained checker `research/check_source_owner.py`, seed360036, executes
the original instructions in the local OsTIrus interpreter with **one successful
MMU mapping**, no stderr/fault, zero numeric tolerance:

* 65,536 P4FE89→P922 calls, exact four shared state cells and both output stores;
* 32,768 four-envelope initialization sequences, exact physical source state;
* 32,768 complete three-LFO initialization sequences;
* 32,768 complete P5648D ordinary/no-matrix source visits;
* 4,096 persistent visits across64 scenarios with original release, zero
 retrigger and positive retrigger sequences.

The source checks compare all42 state words and Y7..YD, including the distinct
LFO3 fade. They cover negative/zero/positive initialization triggers, all three
deterministic waveforms, contours/envelope flags, raw phase/history values,
ordinary descriptor stages, all shifts0..7 and retained level/timer fractions.
Native O2 warnings-as-errors and UBSan pass initializer, live refresh,
release/service/control binding, zero allocations and rejected-branch atomicity.
The native fixtures are authored control tests, not original full-patch audio.

Retained failures include an initial physical-memory fixture above the DSP's
internal range: external X/Y memory aliases there, so installing independent
physical X/Y state overwrote it. Using actual internal physical storage resolves
that harness error. A persistent synthetic fixture seeded an active timer at
its terminal descriptor and legitimately advanced outside its declared six-row
bank; the chain fixture now starts inactive while the independent cohort retains
arbitrary markers/timers. No runtime guard or threshold was relaxed. A native
test initially named a gain field incorrectly and was corrected. Sandbox runs
with shm_open fallback are exploratory; the final successful-MMU receipt is the
qualified result. All failed and successful scalar receipts are retained.

DSP Lab commit `69f0dfbd2f60086074c1f6837e28a5ae7e06eb76` supplies shared integer,
filter and interpolation kernels and owns all temporary workspaces. The local
shared checkout was clean at that published revision. Final temporary compiler
outputs are verified removed; no rendered audio or extracted resources remain.
Private recipes/hashes/failures are copied to campaign
`private/ti2-completion-100/agent036/`. No firmware, tables or audio are published.

## Remaining automatic backend work

This owner does not implement all of P564CB. Actual phase-cache service (035),
shared noise-buffer service, P4FB02/P4FD85 fresh pitch/noise
initialization, P4FE9A control setup (038), the later oscillator/effect helpers,
source descriptor/control producers, matrix callbacks and the complete final
X:C00 source are still separate dependencies. Agent038 consumes Y8/YB/YC from
this owner in the exact filter-coefficient producer. Agent043 subsequently
established that the external expanded bank aliases X/Y; its part-target Y
fields are a distinct segment. These owners must be bound at their actual
addresses, rather than inventing an expanded X-to-Y copy. Agent042 also
confirmed that loader P53104 is RTS, not a waveform producer.

The existing Engine word bus remains a first-filter boundary intervention
until its actual final routing and source producers are connected. This
component does not silently arm it as a complete original source. Agent033's
singleton backend still needs real scheduler/global context (037), graph
construction, oscillator state, pending promotion and retirement before normal
MIDI can drive the completed word renderer. No full two-DSP boot/readback/audio,
MPC/ARM, CPU or hardware acceptance is claimed.
