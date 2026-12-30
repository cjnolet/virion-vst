# Agent039 — actual work retirement and pending promotion

Actual investigator `/root/agent039_retirement_promotion`, exclusive slot-c,
base staged tree `a8e4889602f36e41580bd47aa93831c87d52d781`. New owned files
only. No Engine, existing owner, Patch, effects, schema, shared DSP, build,
installation or device edits. Single internal voices; Multi and audio input
remain excluded.

`ti2_work_retirement.hpp` supplies an executable bounded owner for literal
original work/program/physical/resource identities. It performs actual state,
accounting and list mutations rather than returning a request for some other
owner to invent them. This is a qualified lifecycle component, **not complete
normal-MIDI rendering or complete original heap/DMA ownership**.

## Executed retirement behavior

`Owner::stealOne` follows the actual global saved-work chain, uses the existing
qualified original arbitration and executes P54546 on the selected work. It
also preserves the scan's scratch X1F7D write and P113 selected-program side
effects, including a null selection. The selected and loaded program identities
are distinct. Already-fading state1 still executes P113 on a direct P54546
call before returning unchanged.

P54546 updates X548D9 with the original cost/8 accumulator fraction, decrements
program+4 only for prior state>2, decrements program+5, increments X54142, sets
work+7 to010000 and increments work+D by010000. Previous state5 decrements
program+8, but **always enters immediate retirement**: the conditional SUB
omits `.u`, preserving the prior CMP flags. BGE observes previous>=5, not the
sign of the decremented counter. Previous<5 retains the fading work. Its
optional P55FF7 physical callback tests the **currently loaded** X1F3A, which
can differ from the selected candidate's backing program type.

P55FF7 sets the actual Yphysical2C toFD0000 through work+14. P55FFE/P53658
clear both endpoints of the physical pair, run the original high-water trim,
and write **both** Xphysical2C and Yphysical2C toFC0000. A prior state>FD0000
decrements actual original-part X118 by010000; reaching zero runs the original
nonnegative gate-D clamp. It then restores the actual part126 program context.
A null part126 leaves X54132 unchanged; it does not invent a null selection.
All55 physical identities use R0=`0x50+i*0x32`, never Engine voice indices.
Original oscillator/filter/LFO cells survive this metadata retirement.

`retire` executes the loaded-work P5457D action: global count and fading/cost
accounting, physical unlink, per-program linear unlink, global linear unlink,
active circular unlink or pending linear unlink, and resource deferral. The
last active work clears the original active flag/anchor; removing another
anchor advances it to its actual next link. Empty global work resets X5413C.
`retireInVisit` applies the already-recovered signed activity/X543CE test at
P54453 before this action. Native silence, note-off, fade0 and elapsed samples
never manufacture an original retirement decision.

## Pending promotion

`removePending` implements P547BD's actual previous/next and head/tail writes
plus X54141 decrement. `promoteHead` runs P54714's pressure gate, retaining
fractional arithmetic and **without importing P546A7's separate early gates**.
On admission it removes the actual pending head, computes its real ring offset,
updates busy cost, changes previous state to050000, updates original counts,
inserts into the existing active circle and saves all21 work words. The new
work becomes the active anchor. `promoteReady` follows P54765..769 and repeats
against the new pending head and updated pressure; it never invents FIFO
ordering independently of the original links.

Future timestamps retain the original fractional offset and strict >1536 test.
Overdue requests update the actual shared Y4A/Y4B words: ADDR computes
`B=A+B/2`, not `(A+B)/2`. Both raw stores wrap at24bits; the full untruncated
sum drives the absolute offset. No native PRNG, guessed seed, host timestamp or
constant scheduler clock substitutes for these supplied original words.

## Resource boundary and ownership

The owner contains native fixed-capacity work/program/physical/part/resource
storage. Capacity/generation are native safety guards, not a claim about the
original allocator or polyphony. Setup supplies actual original identities,
all21 saved words, all63 program-context words, physical state/scan metadata,
part contexts, global accounting and shared random/resource-queue words.
Signed24 cost transfers use DSP Lab `floorShiftClampI64x2<3,24>` and
`<24,24>` with explicit floor/saturation; graph/list design stays local.
Caller access is serialized. Events and services allocate nothing, lock
nothing, perform no I/O and add no buffering/sample delay.

Resource deferral implements the P53BEB path whose P53C24 service is an actual
immediate return: an empty deferred queue or its head equal to the in-flight
block. A resource chain appends to a busy queue with the real tail/cursor links.
The empty-queue short-block path is also checked. Missing/cyclic identities,
stale generations and unsupported resource work reject atomically. No freed
resource block is silently reclaimed or reused.

**Remaining resource work:** P53C24 allocator completion when head differs from
the in-flight block, P53B8C/free-bin coalescing, and P53C03's DMA startup for an
empty queue containing a block of length>=3 are explicit unavailable cases.
These must be implemented by the real shared original resource owner; returning
success, dropping the chain or clearing it synchronously would be incorrect.
This component does not supply generic heap/DMA infrastructure or pretend that
such processing is optional. Full Single audio remains blocked on that work,
actual admission/source/control ownership and integration with the retained
program graph pool. Canonical program-bank storage is explicit here; general
P5430B variable graph/control-buffer swaps are not independently completed.

The graph governor's state fields map directly: `reconstruct548D9` and
`retired548DA` map to agent037's reconstruct/retired accounting. The independent
`fading54142` is the retired-work **count**, not X548DA. Root must synchronize
these actual owners at the real P544EE call. Agent041's quality-source cells
share the physical identity but are untouched by this metadata owner.

## Verification

Final qualification uses a noneditable installation of the published DSP Lab
revision `69f0dfbd2f60086074c1f6837e28a5ae7e06eb76`, with both Python package
provenance and include-header hashes retained. Earlier editable-environment
receipts remain superseded development results.

Final original interpreter seed390039, one valid MMU mapping, no stderr or
emulator faults, maximum compared-word error0:

- 32,768 P54546 fade/immediate steals;
- 32,768 full loaded-work retirements;
- 32,768 complete pending-head promotions;
- 32,768 independent pressure-gate decisions;
- 32,768 future/overdue ring and shared-random updates;
- 4,096 selected-versus-loaded program contexts, including unchanged state1;
- 4,096 full P544EE selection-and-steal compositions with program side effects;
- 1,024 repeated pending promotion chains interleaved into existing circles.

Total173,056 cases compare all relevant21-word work banks,63-word program
banks,55 physical metadata rows, part counters/gates, resource links and global
accounting. Native O2 warnings-as-errors and UBSan pass fade→retire→promotion,
physical pair/last-slot/last-note behavior, stale handles, exact previous5
underflow, distinct loaded type, failed-resource atomicity and zero-allocation
checks across the native test. This is not a full two-DSP boot/audio/readback,
MPC/device performance, audible retirement or whole-instrument parity result.

The first sandbox MMU fallback was invalid reference evidence. Later genuine
MMU runs retained three corrected failures: wrong ADDR interpretation, a test
runner that stopped at a nested return trampoline rather than the top-level
JSR return, and incorrectly using the conditional subtraction's result for
BGE. Those receipts remain local alongside superseded successful sources.
Final sources/recipes and scalar results are retained under campaign
`private/ti2-completion-100/agent039`; disposable DSP Lab workspaces removed
all executables, seeded original memory and build intermediates.

Reproduce using the pinned DSP Lab environment:

```
python research/check_work_retirement.py \
  --firmware '/path/Access Virus TI.bin' \
  --original-source /path/gearmulator \
  --original-build /path/reference \
  --dsp-include /path/installed/dsp_lab/include \
  --output /path/new-private-receipt.json
```

Firmware SHA256:
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
No firmware, extracted table, raw original program or audio is published.
