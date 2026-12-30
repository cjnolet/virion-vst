# Agent032: callable literal word FX/output consumer

Actual investigator `/root/agent032_word_fx_output`, exclusive slot-c; diff
baseline tree `5e1c09102658b3214ad32ff23e2a99754d996786`. Virion composition
only; no shared DSP edits, commits, installs, device actions or child agents.
Multi and external audio are excluded.

This is an operational **admitted graph/output stage**, not a completed normal
MIDI Single renderer. It consumes the actual Engine word ring and produces
host floats only after original POSTMIX. Current generic source-boundary tests
do not establish ordinary original final-source, allocator or event parity.
No default/native floating audio path is replaced.

## Callable Engine path and ownership

`Engine::processTI2WordOutput(Runtime&, ringOffset, Visit&,
SingleOutputOwner&, Result&)` drains the real029 literal stereo ring exactly
once when the original early predicate requests it. No floating/native FX sum
is quantized back into words. Failed output admission retains that drained
vector, owner/generation and offset for retry; a retry cannot change whether
ring copying was required. `setTI2WordBus` rejects replacement while a retained
vector exists. Owner/generation, sample rate, alignment and missing source are
explicit errors. Native worker copies clear pending original bindings; source
bindings survive copy/self-copy and transfer on move.

`SingleOutputOwner` is shared by every retained old/new program graph targeting
that actual partY. It owns the original POSTMIX histories, descriptor epoch and
shared main scratch X1E80/X1EC0, whose initial words are explicit setup inputs.
Every `Runtime` owns its independent insert HP, common gain, FilterBank,
Character and cached predicate histories. Construct a separate runtime for a
received successor, including equal selector/program events; reconstructing an
existing runtime rejects. Original owner service decides retirement. MIDI off,
panic, silence and successor construction never destructively reset these
owners here.

After **all** retained graph contributions, call
`Engine::finishTI2WordOutput(SingleOutputOwner&, float* left64, float* right64)`
once for the original global64 epoch. It reads literal lanes12/28, retires the
original descriptor epoch and decodes final signed24 with exact division by
8388608. Silent epochs also service the original delayed unused-lane clearing.
There is no fitted gain, limiter, CC7 compatibility ratio or calibration scalar.
Original P505DC's shift3 supplies the already-recovered factor8. Output mapping
is restricted to the proved main stereo451EC4/TX2→host0/1 route.

These complete-vector endpoints introduce **zero frames of buffering latency**.
Any host collector/reblocking latency is external and must be declared; this
code does not guess an alignment or present an unimplemented streaming wrapper.
Construction/table copies happen outside rendering. Processing allocates
nothing, locks nothing and performs no I/O.

## Corrected original ordering and gates

Agent034's original DSL investigation corrected the initial handoff: actual
FilterBank is table576DF at56540, **before** HP5655B/5655E. Table57323 after the
watchdog is a different module. The maintained order is:

1. P54E05 early predicate; ring copy and admitted pre-FX/FilterBank.
2. Original first-order insert HP; original common gain P5AF5F.
3. P5CBCF silence watchdog X1F4C/4D.
4. Selected57323 module (only selected0 P50C93 immediate-null path supported).
5. Fixed Character; admitted-empty global-post body; original P5CB83 late tail.
6. Admitted-inactive delay/reverb predicate; original shared Single POSTMIX/output.

P54E05 caches its preceding word, initially0 from P54DFE; it skips only when
**current+previous==0**, retaining the real one-vector trailing visit at zero.
The early skip bypasses ring copy/pre-FX/HP and leaves their histories intact;
common gain still runs on the actual shared scratch. Delay/reverb has a
separate cached X566B1 predicate; active processing explicitly rejects.

P5CBCF observes the first stereo words and uses the full accumulator level
difference before limiting its activity store. Countdown0 clears its actual
64-word scratch span. This is independent of later tail detector X1F49/4A.

P57340 is not an empty selector0 body: it calls P50C93. Runtime requires actual
part X63/Y64 words and admits only its immediate return, where the complete
accumulator after ASR+ADD is zero. The exact test is `X63+2*Y64==0`; testing
only the transferred high word would incorrectly admit odd half-word cases.
Non-null cases are `unsupportedPostWatch`, never silently bypassed.

`bindPlan` consumes034's ordered plan, verifies the main alias-port patterns
and supported concrete body identities, and binds owner/generation to setup.
Empty selected bodies retain their alias ports; they are not claimed absent
allocations/pointer0. Loader resources remain a loader snapshot: live table
mutation and concrete heap graph admission still need actual owner evidence.

Supported active DSP is FilterBank5..8 with live original controls→denominator
→numerator→word graph, plus fixed Character1/2/4/5/6 with private coefficient
banks. Character0/3/7/8 explicitly reject, including loader-empty cases. Active
global-pre, distortion, chorus, global-post, delay/reverb and other FilterBank
models explicitly reject. Existing approximate/native Effects is never a
fallback for a requested word stage. The actual HP coefficient producer and
live per-owner visit/control producers remain external prerequisites.

## Validation and limits

Final original interpreter check, seed320057, successful one-MMU mapping and
no emulator fault:

* 4,096 retained HP→common-gain→P5CBCF vectors, 524,288 audio samples.
* 131,072 original P50C93 complete-accumulator null decisions.
* 131,072 original P54E05 cached predicate decisions/history stores.
* Maximum word error0.

This is a component original-instruction result, not a full two-DSP/reference
boot/audio, 512-byte live readback or whole-chain equivalence claim.

Native O2 warnings-as-errors and UBSan pass. Tests include100 vectors spanning
FilterBank5..8×all five fixed Character profiles with synthetic typed resources,
retained histories, a discriminating wrong-order control, explicit-node exact
composition, original resource-plan alias admission for20 private constructor
selections, shared old/new POSTMIX contribution order, epoch retirement, early
skip/trailing histories, strict P50C93 nulls, unsupported models/resources,
failed-vector retry, exact final decoding and zero rendering allocations.
Existing actual Engine wordbus, POSTMIX and live matrix Engine tests pass.
A disposable combined header overlay adds root's exact native-wordbus copy
repair and verifies actual Engine copy/assignment/self-copy/move after a failed
output visit: clone has no original binding; source retry is preserved. This
is not a claim that the root's complete final adapter binary was tested here.

Root owns final wrapper/build integration. Required follow-up remains actual
030 final-source callbacks,033/035 event/work/phase owners, live graph/HP/control
producers, unported selected FX and full reference qualification. Normal MIDI
is not automatically a complete original word graph through this API.

Private recipes, source/input hashes and successful/fallback receipts are in
campaign `private/ti2-completion-100/agent032-receipts/`. Firmware SHA256 is
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`;
DSP Lab pin `69f0dfbd2f60086074c1f6837e28a5ae7e06eb76`. A sandbox MMU fallback
is retained as invalid reference evidence and superseded by the successful-MMU
run. The initial one-second build timeout and the corrected initial topology
assumption are retained failures, not removed from the record. DSP Lab-owned
workspaces removed their binaries/objects/overlays and verified cleanup; no
firmware, coefficient tables, audio or generated bulk data is published.
