# Agent069: original Classic Reverb at the MAIN part subregion

Investigator `/root/agent069_classic_reverb_original`, slot-a, frozen baseline
tree `ea4375ef0d80cbef1bc666cbc5b2200f1dea5e7b` over HEAD
`86c8168175c1c34a732f7e26135c4bc843c6597f`. This implements the complete
negative-X64 P50F14/P51004 audio branch, its retained state, control producers,
constructor and explicit word-output transaction. It does not replace the
ordinary approximate playback path or claim complete Single playback.

## Corrected original placement and ownership

MAIN56576 invokes descriptor563A9, whose563AF wrapper calls P50C8F. P50C8F
adds0x1B to both actual part pointers and falls through P50C93. Reverb therefore
runs **after the selected57323 Delay graph and before Character**, with its own
actual PART+0x1B cells. The earlier name `ownerService50C8F` described an audio
stage incorrectly; its maintained stage name is now `classicReverb50C8F`.
The separate, already-qualified late-tail retirement call stays in place.

Raw112's integer Classic Delay modes do not select the negative markers.
Raw257's Reverb Mode producer selects them in the adjusted part subregion.
Delay and Reverb can run together. Their mutable cells must not be conflated
merely because both processors use relative offsets63..6F. Each physical
subregion belongs to the shared `SingleOutputOwner`, across retained Runtime
generations. Ordinary mode/type publication preserves its audio histories.
An explicit actual state snapshot is published without inventing a reset.

The P50EF5 constructor clears both actual allocation descriptors and filter
histories, stores the actual owner stamps, and preserves the other controls,
phases and profile histories. `constructClassicCells` checks the actual part
identity, applies those stores and invalidates both native allocation caches.
It is a setup operation. It neither clears nor frees the caller's original
heap, creates an allocation, nor asserts DMA completion.

## Separate late raw511 signal delay

The later MAIN5658C..565A2/X566B1 branch is a different signal-delay graph.
Its511 receiver binds P565A8, which computes X565A7 capacity from actual Y45
and publishes X566B1 from its own raw input. The DSL uses separate5C3D8
allocation,5C344 writer and5C26D reader nodes for the stereo lanes. The local
parameter description calls511 `6F_Undefined127`; no product name is inferred.
It does not require external input and remains in the broad completion scope.

The current names are `raw511LateDelay`, `raw511LateDelayGate` and
`unsupportedRaw511LateDelay`. Legacy status/stage aliases preserve ordinals11
and14; the old Plan source/join constants also remain aliases. Original raw511
producer cases and Classic Delay/Reverb callback-body controls verify that
ordinary effect activation does not inherently publish this separate gate.
A nonzero actual current/previous raw511 predicate remains explicitly
unsupported until that separate graph is implemented; it is never treated as
an enabled-Reverb proxy or an external-input exclusion.

## Signal and control implementation

`ti2_classic_reverb.hpp` composes the shared original Classic mono/dry prefix,
time/depth producer, retained time smoothing and activity publication. It then
performs the original64-to32 average, retained fractional pre-delay/filter,
all three negative feedback modes, complete32-iteration lattice, modulated
fractional readers and32-to64 stereo reconstruction. X/Y accesses share the
actual external ring. All MACR rounding and accumulator-to-word boundaries
retain the original arithmetic. No floating reverb, fitted coefficients,
invented startup clearing, limiter or repeated-wrap replacement is used.

The pre-delay's saved B1/B0 history has **B2=0** when its original stamp is
zero. Sign-extending that pair as a signed48 value is incorrect for a negative
saved high word. The complete accumulator and interpolation step have their
own original checkpoint cohort. The full lattice retains its phase and four
tap pointers; stereo reconstruction retains the preceding left/right words.

The authenticated resources contain each actual44-word profile copy, profile
curves, damping lookup aperture, mode records, clock divisions and the actual
Y4696C predecessor. Geometry's fourth-and-following tap coordinates are relative
to the original pre-delay endpoint, including its pre-wrap address. The
extractor authenticates the firmware, descriptor/wrapper, MAIN placement and
receiver registrations. Parsing validates layout and word bounds; it does not
authenticate arbitrary caller-supplied resource bytes.

Raw257..265 producer bodies include Mode, Mix, Type, Decay, Damping, Color,
Time, Clock and Feedback. The mode lookup preserves fractional bit15's odd,
cross-record access. Reverb Mix's actual A input differs from the Delay Mix
frontend. Reverb Color includes its original +12 offset. Decay and Damping
also update the otherwise inaudible retained LFO descriptor and notification.
High fractional envelope-rate inputs can read Y4696C; the shared helper now
accepts that explicit optional predecessor and rejects a required missing one.
Clock selects its original division and stores the owner stamp; time/depth
recomputation occurs on the next explicit audio visit, not eagerly in that
receiver. No host tempo, cadence or rate conversion is inferred.

## Allocation and ordered transactions

Restore requires an actual populated16382-word ring snapshot, its aligned
physical base, literal retained part state and private resources. Visits supply
the original executing-DSP globals and coefficient cells. The ring allocation,
DMA population and scheduling events remain explicit external inputs.

Reverb Owner allocates two Graph buffers on the setup thread and stages by
copying into its persistent work buffer. On this build Graph occupies66824
bytes, Owner24 bytes; the two buffers total133648 bytes excluding allocator
metadata. Rendering allocates nothing and avoids a large stack clone. The
per-vector copy and validation cost is not an MPC performance qualification.

Original single-wrap AGU operations use DSP Lab's published addressing helper.
A pre-delay access outside the ring requires actual canonical heap words.
Missing memory rejects the visit atomically. It is never filled with zeros or
folded with mathematical modulo. The qualified lattice's actual profile and
coefficient contexts stay within their supplied ring; an escaping unsupported
lattice aperture is also rejected.

Delay journals all128 ordered stores, including its owned ring. Reverb hydrates
its cache from the canonical aperture and forwards those earlier stores. Its
outside-ring reads prefer its own newer journal, then Delay's earlier journal,
then the actual aperture. Both stages commit only after all MAIN/POSTMIX checks,
in Delay-then-Reverb order. Both caches refresh from the final canonical memory,
including when Reverb takes its null branch. Borrowed simultaneous-owner heap
contexts must identify the same actual aperture and cover both rings; validation
precedes commit. Copies therefore retain independent current values.

Every exact word-output visit now requires either the restored Reverb owner's
actual context or an explicit `ImmediateNull` observation proving P50C93's
first zero-sum early return. An omitted stage is no longer silently accepted.
The previous native composition fixtures now state their synthetic null words
explicitly. This tightens the unpublished component API; it does not promote
normal playback or infer an original null from an effect knob.

## Qualification

The maintained extractor, checker, original oracle and native test are
`research/extract_classic_reverb.py`, `research/check_classic_reverb.py`,
`comparison/reference/classic_reverb_check.cpp` and
`tests/ti2_classic_reverb_test.cpp`. The native test runs a synthetic contract
fixture without arguments; supplying a private extracted resource additionally
tests its real parser/corruption cases. Synthetic fixtures are not original
audio measurements. Firmware, resource contents and memory/audio arrays stay
private; only scalar provenance is published.

Final O2 and O2+UBSan builds use a fresh installation of the published immutable
DSP Lab commit `034a2c5e5a0253810a9564d0ea55ba8e38944d13`, through installed
`get_include`, with no development include override. Each build runs separately
with generated contexts and16 previously captured actual two-DSP44.1/48kHz
rate contexts. **Each original run compares107156928 words/full-register values
exactly**, with one genuine MMU mapping, zero emulator faults and empty stderr.
Repeated runs are not additional independent investigator or preset counts.

The declared cohorts include131200 independent raw511 producers and
Classic/Reverb gate-preservation checks,4096 whole-part constructors,4096 immediate-null
vectors,65536 full56-bit pre-delay ramp checkpoints,131200 complete control
contexts for each of seven producer bodies, separate decay/damping checks, every high
fractional word distributed across the four profiles,262272 mode cases,
256 full lattice cases and2048 retained full audio visits. The latter cover
all profiles and negative modes, silence/tails, mono/stereo input, Off/on,
Mix0/max/full-fraction transitions and profile retunes. Actual rate contexts
are distributed across modes. Captured rate cells qualify supplied inputs,
not universal global producer timing or complete preset audio.

Another64 original Delay-then-Reverb cases exercise legitimate stores from
one allocation into the neighboring Reverb allocation. They compare8380416
physical heap words plus audio; **all64** controls distinguish omission of
ordered forwarding through output or retained ring state. They do not assume
disjoint effect memory to conceal aliasing.

Eleven native suites pass in both builds: Reverb, word output, Vintage3,
Analog Boost, Stereo Widener, Speaker Cabinet, Comb, Character graph, LFO
control owner, LFO word source and remaining LFO waves. Reverb's checks include
strict missing/null contexts, part identity, malformed resources, retained
generations, simultaneous Delay/Reverb, complete heap rollback after late
POSTMIX failure, retry, independent copies, constructor invalidation, null-stage
cache refresh,1024 allocation-tracked isolated visits and128 aliasing runtime
visits with zero allocations. [The scalar receipt](../../validation/ti2-completion-100-agent069.json)
records source/evidence hashes and cohort boundaries.

## Limits and retained failures

Positive markers produced by fractional Reverb-mode inputs are decoded exactly
but this negative-branch Graph explicitly refuses their positive audio branch.
Actual allocator/DMA completion, complete template/voice producers, automatic
streaming, original host timing, full presets and ARM/MPC resource costs remain
separate integration work. Caller-owned heap access is serialized by the caller.
No commit, push, installation or device action occurred.

Private receipts retain failed hypotheses and diagnostics: an unconstrained
coefficient fixture requiring missing memory; short-immediate sign recovery;
parallel-move ordering; missing nested damping lookup; filter-history order;
unsigned fractional test decoding; profile endpoint-relative coordinates; an
oracle accumulator-extension overload error; a nondiscriminating AGU fixture;
the real Y4696C predecessor edge; a temporary baseline merge that omitted Comb;
and a nonexistent regression filename. Acceptance thresholds were not relaxed.
Diagnostic shortened-loop execution is identified as diagnosis only; final
acceptance runs execute the untouched original instruction loops. Scratch
resources, seeds, binaries and compiler outputs are removed by DSP Lab's owned
workspaces. Concise receipts, recipes and implementation patches remain private.
