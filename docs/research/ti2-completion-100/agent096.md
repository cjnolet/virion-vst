# Agent096: canonical physical-note and program-event ownership

The input tree is `4f2d0926dd5466ff5310e2f2ec01149e0ecd0c8c`. Before
restoring the owned slot, the complete094 export was verified against patch
SHA256 `29bf91d46199fb68921f748b4ada6b406a0ace53b8b2a699f2efe2261ef36eb5`;
all exported standalone sources were present identically in the root and slot.
Tracked slot files were then restored to the requested tree. Private and
untracked files and Git stores were preserved. No commits or Engine endpoint
changes belong to this delivery.

## Implemented owners

`ti2_note_owner.hpp` consumes original arpeggiator requests synchronously in
the same canonical journal. It implements ordinary and retained/mono physical
admission, duplicate-key ownership, raw release velocity from X4923B, pedal and
hold release, direct Matrix keys, actual physical pairing/spread, phase-cache
reuse and shared RNG advancement, actual program-frame save/load, linked work
allocation, work activation, global/owner/circular/pending list insertion, and
original immediate/delayed/pending admission. It uses existing qualified
`voice_work`, `voice_admission`, `phase_history`, shared program selectors/frame
owners and the original linked/raw allocator. It does not invoke native
`Engine::startVoice`, assign Engine lane indices or manufacture a replacement
steal policy.

Physical exhaustion follows the original P1A2 caller return, including partial
paired admission when only one physical entry is available. Missing words,
resources, required register/peripheral context or nested owners reject the
complete pending transaction. An original successful partial admission is
distinct from such a failed native transaction.

P5419E includes its early deadline/+14 stores, state6/7 admission, actual paired
program-ring allocations, matching older-owner demotion, selected/loaded
identity restoration, load accounting and the real097 P56119 clock owner.
P544EE/P54546/P5457D implement original steal selection, fade/retire state,
physical unlink/high-water handling, all work-list removal and real P53BEB
resource-chain service. Resource reclamation/free-bin updates and genuine DMA
arm/fill compose095's canonical resource owner; completion remains a separate
actual event. The final physical gate executes original P4FD00's word update.

Both sides of the original identity threshold are implemented. P547E5/P5483F
direct-work admission/release include retained-note RAW3 allocation, push,
restore, removal and real P53BDC/P53B8C release with actual Y0/Y1/R3/R6 returns.
These internal identities are not classified as UI Single or Multi mode.

The P53CDC player processes actual strided program-event records: program
lookup/loaded aliasing, retained owner selection, original delayed-on and
current-off timestamps, physical or direct-work routing, cancellation tags,
deadline changes and original output-buffer clearing. Negative control records
require their actual P52CAD router continuation. No host scheduler or invented
time conversion is inserted.

The original key-scale history P53292/P532AF/P53301 includes pitch-class
duplicate counts, mask normalization, supplied private classifier/interval
resources and original transfer arithmetic. The loader owns X485A8..48B09 and
X48B03..48B0E; the processor does not generate replacement scales. P53285 owns
the actual sequential map/reset stores. The scale endpoint's nonnegative
original note domain is explicit; unsupported inputs fail.

P535A3 sustain and P5359A hold-enable execute actual global/part gating,
controller-owner stores, ordinary/Matrix physical pedal dispatch and the real
arp retained-key updates. The shared `ti2_physical_note_control.hpp` contains
P535AF/P535F1/P535F5/P535C2/P536F1/P5332B; the note owner composes this shared
layer. Its independent early export also unblocks095 program snapshots.

Arp Send P523EB/P523ED uses the actual output ring, channel/status words,
modulo640 cursor, M0<-M1 restoration and explicit pending XFFFFC2 control word.
It does not send external MIDI before the outer transaction accepts.

## Sequencer interoperability corrections

The arp request carries actual selected callee R1 for P5419E. Original P113
and P24C selection stores now execute before that request, including loaded
identity aliasing to X1F38 and the distinct X54136 store. The shared
`ti2_program_context.hpp` early export owns P113/P24C/P124; selection is never
confused with descriptor-bank loading.

Request/Registers carry explicit optional signed24 context for N5, M0, M6,
R5, M1, the serial control word, R3, M5 and R6. Sequencer-produced key/pattern
cursors, N5 and the user-converter R3 are propagated from their actual
instructions. Mutable consumers return actual Y1/Y0, program and context.
Absent required values remain unavailable. Source-entry comparisons include
actual physical/part identities, pitch/velocity, trigger, N5/R5/M0/M6/M5/R6/
M1/R3. There are no guessed register reset values in the runtime API.

The original P517A6/P517B9 released-key scan visits the end word for a nonempty
list. The prior094 cohort left that word's low bit clear and did not expose
its exclusive-end loop.096's discriminating hold/sustain cases reproduce
native key count7 versus original6, then pass with the actual inclusive visit.
095 independently found the same defect in an integrated snapshot/rebuild
case. Empty lists retain the original early return. This correction and its
failed receipt are retained explicitly.

## Transaction and continuation contract

`Read(wave_cache::Space,unsigned)->optional<int32_t>` supplies actual canonical
words. The existing8192-entry journal forwards staged stores; external physical
aliases use the existing canonical key. Actual stores can define their
destination. No borrowed image view or processor pointer survives an event.

`Call` is `{entry,part,partY,physical,program,pitch,velocity,control,context}`.
The nested signature is `bool(Call&,const Read&,Journal&)`. `physical` is the
actual physical identity for P564CB; `program` is actual callee R1 for P56119.
Y1/Y0 are raw `pitch/velocity`, including meaningful fractions. Required source
inputs are already staged in X/Y0, X/Y2, X/Y3, actual physical/expanded cells,
X49238/39, pair/spread and work bindings. The source owner returns actual
changed context and Y1/Y0. Missing or unsupported branches return false.

`Dependencies<Sources>` holds a fixed value source policy and a pending real
resource-manager value. Its heap borrow must reference the actual canonical
owner's initialized span and be rebound when that owner is copied or reset.
It synchronizes free fields from the journal on acceptance and directly
composes real P53BEB/P53BDC plans. Sources must own their complete mutable
pending state by value; a reference to an active mutable LiveOwner would not
satisfy this contract.

`processOwned`, `processOwnedKernel`, `processArpeggiator`, `processQueue` and
`processDirect` retain both words and dependency state until their complete
operation accepts. The caller publishes accepted memory, registers,
peripheral and resource state together. The lower-level consumer is available
for a caller that already owns this outer pending copy. Processing allocates
zero memory. P53CDC takes the actual entry R0 with original N0=$20;
P547E5's retained released-work branch takes its actual raw56 incoming B where
the firmware uses that preserved accumulator.

Three genuine surrounding services remain explicit bindings:

- P564CB complete source initialization belongs to097. The oracle cuts only
  that entry in source-dependent cases; it does not render a substitute source.
- P51AA9 binds093's real LiveOwner note-on control flush through098, including
  canonical scratch and returned register ownership. Its callback can redirect
  Y481A2; no fixed returned R5 or missing M5 is assumed.
- P52CAD is the real queued MIDI/control router owned by the ingress/renderer
  coordinator. An unavailable router rejects the pending control record.

The ordinary renderer/event coordinator, full source/filter audio path and
wrapper/preset/hardware qualification remain separate campaign work. There is
no full-synth sonic or device-performance claim in this export.

## Qualification

Final optimized and UBSan runs each pass186,936,250 exact note-owner checks
across27,776 scenarios. These cover eight raw physical/direct counts,
full/partial pool exhaustion, pairing/spread, phase hits/misses, shared RNG,
loaded/detached owners, mono modes, held/duplicate key lists, sustain/hold,
resource retirement/DMA arm-fill, direct retained RAW3 records, private scale
lookups, queued events/cancellation and real clock-program composition.
Source initialization requests and their ordered register context also match.

The corrected arp prefix cohort passes34,366,022 checks across40,802 scenarios
per build, including all original094 cases, actual program selectors, explicit
register context and discriminating end-word low bits. Those endpoint cuts
remain prefix boundaries. Independent early selector and physical-control
cohorts pass36,864/12,288 and2,844,672/6,144 checks/scenarios per build.

Native tests use the canonical memory owner and concrete pending resource
state, with an explicitly labelled source observation/rejection probe. They
verify all eight counts, duplicate release/work service, synchronous actual
arp requests, later-owner rollback, missing-memory/capacity failure,
copy/reset heap rebinding and zero processing allocations. They do not claim
the probe is a source initializer.

Every original run requires genuine MMU setup, empty stderr and the actual
supplied firmware/library cohort. Fallback MMU output, faults or diagnostics
invalidate a reference. Firmware SHA256 is
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`;
DSP Lab remains pinned to `4c2807e9a1a039317093629e477d3c9ef69a6de6`.
Receipts retain exact source/resource/library hashes and compiler commands.
No CPU timing, plugin installation, restart or audio render was performed.

Earlier failed hypotheses and invalid fixtures are retained privately,
including missing original accumulator extension initialization, P257 Matrix
restoration, the P53DAA/P53DAB entry distinction, queued-off accumulator
clobber, negative-trigger velocity retention, channel-selection parallel
flags, retained-list sentinel/program-pointer overlap, strict missing-word
status, inclusive sustain scan and user R3 propagation. No tolerance,
reference offset or fitting was relaxed.

Private receipts, recipes and export manifests are under
`private/ti2-completion-100/agent096/`. DSP Lab owns and removes disposable
seeds, binaries and build products. Decoded scratch and verified interrupted
workspaces are removed after retaining findings; original firmware, shared
libraries, maintained code and Git stores are preserved.
