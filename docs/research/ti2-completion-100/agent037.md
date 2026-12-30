# Agent037 — original graph governor and ring owner

Actual investigator `/root/agent037_graph_budget_scheduler`, exclusive slot-a,
staged baseline tree `d09f7f0fbf7d45b8ef4117f07b4deb260eff4015`.
Only new governor/header, checks, extractor, report and scalar receipt are owned
here. Engine, Patch, effects, schema, Makefile and existing source stay intact.
Multi and external input remain excluded.

`ti2_graph_budget.hpp` implements original P548FA..549E4 scalar governor,
P549E7 accounting reset, P549F9..54A17 per-program cost accounting, and
P55267/P55284 ring observation/reader advancement. This is executable owner
composition with genuine ring inputs, **not completion of the entire scheduler,
original source backend or audible Single renderer**. Graph-load, retirement
and quality side effects must come from their actual original owners; no
success stub, host CPU proxy, native quietness or inferred deadline is supplied.

## Original arithmetic and ownership

P55267 observes actual R7, Y55247 and X5524A. It subtracts the reader plus2048
and the original32-word bank offset, then adds8192 once if negative. Its division
pipeline produces `floor(distance/8)*0x4000`. The result is compared with retained
X55249. **Returned A is wide and can reach0xFFC000; stored X55249 saturates to
signed24.** Replacing returned A with that stored peak changes subsequent load
arithmetic. Original returned B is this wide A minus0x400000, used by the
P55259 readiness branch. The reader advances2048 words and wraps by8192 at
0x4C000; this is a separate original epoch, not the host block or voice span.
Out-of-domain ring distances reject instead of inventing additional wrapping.

The governor keeps X548CE..DD as distinct words: net, target, base, rise,
filtered/total, governor, limit, busy, retired/reconstructed costs, extra and
prior/current program costs. It preserves both smoothing coefficients from
private original resources and the full combined MAC accumulator. The first
high-path pressure test uses the smoothing fraction still in A, not just the
stored target X548CF. Repeated actual successful stealing tests use the then
updated stored target and actual accounting fields. Failed/unsupported owner
operations propagate explicitly; they never report synthetic successful work.

The low-to-high load callback occurs after the first target update but **before**
P54955's target=base+8. The tail quality callback occurs **before** mode
normalization/forced128. Native tests cover these actual boundaries. Program
accounting retains the original signed56 accumulator wrap before the final
signed24 transfer; it does not substitute an unrestricted floating sum.

The governor's mode sentinel is signed0x800000. It is not a native integer128.
Likewise work-limit long literal256 and the short immediate Q16 unity are
independent. Deferred graph span/cooldown remains the existing graph-clock
owner, and per-part vector preparation remains separate.

## Executable integration contract

`SingleOwner<OriginalOwners>` owns an explicit `Startup` snapshot containing
all governor words, ring peak, original reader/bank, retained X55248 and the
private nine-word threshold curve. It exposes:

- `serviceAtGlobalBoundary(originalR7, background545FC, programHead54131)`:
  actual ring observation followed by the recovered governor composition;
- `recordBackgroundLoad(originalR7)`: original P53865/67 load observation/store;
- `beginAccountingPass()`: separate P5386D/P549E7 reset, after the intervening
  original P53869/6B services;
- `advanceReaderEpoch()`: actual P55284 reader/peak transition;
- `refreshAdmission(Budget&, background, retiredCount54142, actualSpan,
  actualCooldown)`: publishes the genuine dynamic admission inputs while
  preserving the caller's program cost, event time and base ring.

Retired count X54142 is distinct from retired-cost word X548DA. No guessed
conversion from native voice count supplies either one. The constructor does
not assert boot initialization, host frame-zero phase or a particular sample
rate. The original global service is after event/source services and before
P53855 graph aging. Caller ordering and genuine original ring state remain
required, independent of host callback geometry.

The required real owner methods are `load(Word coordinate) -> bool`,
`steal(State&) -> optional<bool>`, `cooldown() -> Word` and
`qualityZero() -> bool`. A missing optional from `steal` means unavailable;
false means original P544EE returned zero; true means its actual side effects
ran and changed the appropriate storage/accounting. The tests' marked doubles
only validate composition and are never production implementations.

Agent039 owns full P544EE/P54546/P5457D/P55FF7/P55FFE/P547BD retirement and
promotion work. It received these state/operation signatures directly.
`load` must execute actual P54A35, including X54A2F override, X54A2C/current,
X54A2D/prior, all three private dispatch profiles, owner count X5412E, rebuilding
X545FD and the graph-clock/quality states. It cannot just store a new load flag.

`qualityZero` executes P56268 with A=0 and actual Y16=1, storing X56267=9.
Other P56268 calls receive their actual load-table ordinate. Full P56274
quality dispatch also reaches P4F8E2/P4F8BB: Y34, X4816D/F, Y46A5A..5E,
Y545FD, physical scan X49236, the private469CA table and actual P4F8F4/P4F90D
coefficient/instruction-patch context. Its changed-quality path marks physical
X26 bit22 (original immediate `#$16`) and copies physical X18 into X/Y15, X/Y16 and X23. These mutations
must reach the real oscillator/source owner; toggling an isolated native flag
would not implement that callback. Root's next quality investigator owns this
remaining backend and received the concrete context.

`research/extract_graph_budget_resources.py` authenticates the original helper
anchors, extracts the private threshold curve, coefficients and three load
profiles, and explicitly labels the result a **loader snapshot**. Startup/live
state and instruction-patch epochs remain separately required. No resource
values are embedded in maintained source.

## Validation and limits

Final O2/warnings-as-errors and UBSan native checks pass ring-wide/stored-peak
separation, reader lifecycle, governor pressure, mode/cooldown, reset,
composition, missing backend propagation, callback ordering and zero allocation.
The original OsTIrus interpreter passes **303,104 strict cases**:32,768 each
for beginning, low branch, high branch, high completion, reset, program
accounting, ring observation and reader advance;40,960 tail cases, including
8,192 with the actual private threshold curve. All compared states, wide
pressures and ring outputs agree exactly. Seed370037; successful one-MMU
mapping, no stderr or emulator faults. This is an instruction/component
cohort, not a booted two-DSP audio/readback, JIT timing or MPC hardware result.

The original pure header methods preserve accepted signed-word arithmetic and
reject missing/out-of-range resource/ring domains. Tail requires the supported
nonnegative load-table coordinate; program accounting bounds the wide product
before shifting. Unsupported domains are not silently mapped to another graph.
Whole-owner services can retain partial original state when a required backend
reports unavailable; they do not promise transactional rollback of external
original side effects.

Early checks retained compiler setup failures (missing word helper include and
signed PC comparison), a checker extension-register error, and a corrected
Python resource-helper import. The extension error wrote A2 through a24-bit
register overload; the original requires the8-bit overload. Those mismatches
were invalid harness setup, not accepted numeric tolerances. Final source hashes
are in the receipt. No failed case was hidden with gain, fitting or relaxed gates.
All DSP Lab-owned compiler/executable workspaces were removed and verified.
No firmware, table, raw disassembly or audio is tracked in this patch.
