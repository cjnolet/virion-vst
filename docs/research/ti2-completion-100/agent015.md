# Agent015: Character receiver, construction and old-owner continuation

Actual investigator `/root/agent015_character_selector`, staged baseline tree
`e3d2c139744bf75968cc78c7d75e7bdb44034163`. Scope is Single fixed Character
selectors1/2/4/5/6. Selector0 is **Analog Boost**, not a global bypass; its
Amount0 arm is an original control, not an implemented identity fallback.
Multi and external audio are excluded.

## Recovered behavior

Every tested extended-SysEx Character write causes owner reconstruction,
including same-selector writes6→6 and1→1. Two repeated writes of0 and reentry
0→6 also rebuild. Sending the same complete Single SysEx program twice rebuilds
twice. This is received-event behavior; a native setSettings poll must not
manufacture a received event, and comparing the selector value alone must not
discard an actual received event.

P57CC3 stores the selector and, when its owner exists, enters P541F6.
P541F6 compares active owner identity X54148 against X[r1+2], not selector
equality. Matching identities return; otherwise P54270 demotes the previous
owner state, P5427A preserves its state and allocates a new descriptor, and
P5423A marks the new owner for graph construction. The original state operands
are signed24 encoded words:5 means0x50000. P54270 maps5→4 and states>5→1;
states<5 remain unchanged.

P550E4..P55131 services staged construction. P5513D/P55177 construct three
graphs: X1F64 and X1F67 are the small control graphs; **X1F6A is the audio
graph** whose template is X1F69. P5518F is a NOP after the audio constructor
returns, before its length field is stored. The captured constructor end R3
and X1F6A delimit the actual new graph. Its relocated descriptor entry words
identify the original kernels. Every captured fixed graph has the expected
topology, zero filter histories and the original negative gain sentinel.
This includes same-selector and same-program reselections. Consecutive new
graph roots differ; this is fresh construction, not in-place state reuse.

**Existing notes retain the old audio owner.** With one held note and eleven
selector edits, the original Bass Enhancer graph keeps executing after its
owner changes from state5 to4. Adding a new held note after each edit admits
new owners while old owners continue, including states3/4. Full-audio gain
observations show multiple audio graph roots in the same host callback
contexts. A single global destructive reset on a selector event would erase
this behavior.

The source explains this distinction. Internal P000DE0 iterates owners with
state<7; its P000E65 service executes that owner's X1F6A audio graph. New note
admission through P5419E/P541C4 marks other matching owners for retirement;
P54185 waits for an old owner's associated voices to finish before moving it
to state2 and its release service. P5414C/P542B8 eventually release owners.
The complete owner pool, voice association, release detector and scheduling
are broader Engine requirements, not implemented by this patch.

P000E53 contains a conditional common-bus fade: when X1F6D enables its service,
state>4 adds X5412D to X1F6E, otherwise it subtracts with a zero floor; transfer
saturates at signed24 maximum and copies the result to X1F6D/X1F4C. The observed
step is0x100000. **Do not impose an eight-vector crossfade on Character.** In
these live Single cohorts the common gain only executes its initialization
at unity; no intermediate common-gain target is observed. The enabled-service
condition is material. Constructor occurrence does not imply immediate
activation or destruction of the old graph.

## Original execution evidence

At both44.1/48k, thirteen constructor observations per DSP cover eleven selector
events plus two same-program reloads. Each DSP has434 initialized history words
checked across those graphs, including common bus nodes. The observer resolves
relocated kernel entries from original X descriptors; it does not assume every
runtime routine still executes at its loader-image address.

The held/new-note gain cohorts observe:

| Rate | DSP0 gain callbacks | Observed graph roots | Callback contexts with multiple roots | Common gain initialization calls |
|---|---:|---:|---:|---:|
|44100|13002|14|461|28|
|48000|12948|14|459|28|

All28 common gain observations at each rate have ownerstate5 and unity target;
DSP1 has no audio gain callbacks in this Single recipe. Both DSPs do execute
the constructors. These are delayed stock-JIT callback contexts, not exact
instruction-retirement or sample-accurate event times.

Every declared full-audio experiment freshly calibrates its unchanged golden
binary and requires complete golden/repeat/observed WAV byte equality, exact
initial and final512-byte live controls, two MMU mappings, zero emulator faults,
finite non-silent output, rate and frame geometry. There is no fitted gain,
delay or normalization. The sine-derived Single starts its note at65536;
selector events run73728..155648 at8192-frame spacing. Reloads are172032/196608;
new-note cohorts add held notes1024 frames after each edit. The recipe uses256
frame host callbacks and229376 frames with reloads. It does not qualify rapid
edit coalescing, every preset, or complete native/reference sound equality.

An independent isolated interpreter checker executes8192 owner identity
decisions,256 encoded owner-state transitions and8192 fade updates against
original instructions. That cohort uses an isolated memory model and is
explicitly separate from the two-MMU full-audio cohort.

## Native hook API and integration boundary

`ti2_character_lifecycle.hpp` adds `FixedLifecycle` around `FixedRuntime`:

- `receiveSelector` and `receiveProgram` explicitly request fresh construction,
  including equal values. Routine settings refreshes supply no receive event.
- `constructPending` builds fresh histories using copied validated resources
  while the current owner continues. Unsupported selectors/rates and missing
  resources have distinct pending states and no substitute algorithm.
- `activatePending(replacedOwner)` requires a complete original64-frame vector
  and an explicit caller-selected activation boundary. It transfers the entire
  old runtime to caller-owned storage, preserving history/vector continuation.
  A caller pool can retain multiple old owners; the adapter chooses no pool
  capacity, fade, retirement deadline or voice routing policy.
- `prepare`, resource replacement and reset are explicit native setup ownership
  operations. Current-rate replacement invalidates the current graph; replacing
  the other supported rate preserves it. Setup callers must request subsequent
  program construction explicitly. This is not a firmware rate-change claim.
- `ownerUpdateRequired`, `oldOwnerStateAfterUpdate` and `advanceOwnerFade`
  express the recovered low-level owner decisions with encoded-word operands.

Parent hooks belong in the actual raw282 receiver and full program loader,
then the owner-construction/voice-admission service. Do not call receive from
each `Effects::setSettings`, deduplicate equal received selectors, replace all
held-note owners when activating a new owner, or interpret selector0 as bypass.
The existing Engine/effects/schema/shared DSP files are unchanged here. Normal
global-FX admission still requires parent-owned program/voice owner routing,
retirement and the separately investigated internal float-bus bridge.

The native test passes optimized C++17/O2 and UBSan, covering fresh same-selector
and program construction, unchanged active continuation while pending,
complete retired-owner continuation, mid-vector activation rejection,
unsupported algorithms, resources/rates and zero processing allocations.
Build registration should add `tests/ti2_character_lifecycle_test.cpp` plus the
existing allocation probe; no shared CMake or Engine files are edited here.

Private receipts, recipes, source/binary/input hashes, calibration, diagnostic
logs, failed hypotheses and cleanup results are retained under
`private/ti2-completion-100/agent015/` in the campaign checkout. Owned reference
audio, readbacks, graph snapshots, gain captures, compiler products and transient
workspaces are removed. No firmware, coefficient banks, captures or audio enter
the public patch. No commit, push, install, device access or restart occurs.
