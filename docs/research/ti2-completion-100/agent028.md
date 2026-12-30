# Agent028: original LFO2 deterministic word source

Baseline staged tree `64724b1f944130a6040a48645c3516bd7033128e` is preserved.
This investigator adds a separate raw integer LFO source; no Engine, Patch,
existing floating LFO, DSP composition, schema, wrapper or build file changed.

## Delivered behavior and qualification boundary

`include/virion/ti2_lfo_word_source.hpp` implements the actual original P35C /
P305 source service for sine P4F525, triangle P334 and square P4F51A, including
all original contour words, ordinary/envelope phase arithmetic, and six raw
state words. `initializeUnshared` implements P360 -> P4F5A0 initialization for
those deterministic callbacks with Yvoice30<=0 and no LFO clock subdivision.
It includes original phase selection, history initialization, trigger flags,
keyfollow/rate-table interpolation and jitter contribution. It never samples,
quantizes or resets from the existing floating native LFO.

**This is a qualified component, not completion of the original LFO owner or
full-instrument parity.** Saw, random/sample-and-hold, smooth random and custom
wave callbacks, positive shared-owner/unison copies, clocked retrigger service,
raw-parameter setters and actual native owner scheduling remain open. Unsupported
branches reject without modifying state. In particular a Single patch may
still require a currently unsupported shared-owner or clocked branch. Do not
silently substitute the native floating LFO for rejection.

Firmware SHA256 is
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
The user's existing reconstructed loader stream SHA256 is
`1fd456eb3d3f6f9ec3048a68886a84ac1f98a4ef68a9beabbccb36af06f3ae13`.
The extractor authenticates that stream before using existing DSP Lab-backed
`reconstruct_dsp`; no private table, firmware or reference audio is embedded.

## Actual word ownership

P35C adjusts the part pointer by -1F then enters P305. P355 uses -27 for LFO1.
P363 uses -17 for LFO3 but adds a separate post-source fade; this component
must not be claimed as a complete LFO3 service. The common state is three
X/Y pairs: Xlane0 rate basis, Ylane0 preserved; Xlane1 phase accumulator,
Ylane1 phase history; X/Ylane2 waveform histories. Deterministic callbacks
preserve X/Ylane2 on ordinary service.

Descriptor X0 is the original rate coefficient; X1 is the original callback
address; Y0 contour; Y1 flags; Y2 phase offset; Y3 clock subdivision. These are
original words, not raw MIDI bytes or normalized knob values. Clock=0 selects
the qualified ordinary branch. All six state words and A1/B1 return words
are compared exactly against interpreter execution.

The ordinary increment uses the two original MAC terms and an upper limit
of **020000**, before the explicit Y4856B shift. It is not a two-integer cap.
Without flag bit17 the phase stores A1 with word wrap; with bit17 the phase
stores a saturated accumulator transfer. The following phase offset transfer
discards its fraction before waveform execution. All three callbacks clear
Ylane1 through X1=0. Envelope mode returns the waveform's B through A.
`Result.bipolar` is that original returned A1, including this envelope-mode
substitution; `Result.unipolar` is original B1. These labels do not establish
an independent matrix source-ID mapping.

P360 initialization selects N1=8 before P4F5A0. Negative X49238 leaves all
state untouched. On the unshared owner path, the part mode and flag bit18
select original initial phase versus prior Yvoice2E; the template's phase and
waveform histories are copied without invented clearing. P5BE uses original
X3 note/pitch, Xpart[-8], Ydescriptor4 keyfollow depth, and X4923A jitter.
Its table coordinate retains the original arithmetic ASR18 and interpolation
fraction. Envelope/keyfollow flag branches install their original fixed rate
basis; retrigger flags install phase800000. Initialization dispatch passes
X1=flags to the waveform, so Ylane1 becomes the original flags word, rather
than the zero written during ordinary service.

The `Initialization` structure requires these raw source words explicitly.
It does not infer X3 or part mode from MIDI note names, or infer shared/poly
ownership from a UI label. Descriptor/template input ownership remains with
the original part/control producer. Unknown/out-of-resource coordinates reject.

## Resources and shared arithmetic

`research/extract_lfo_word_resources.py` emits private `VirionLfoWords 3`:
129 original sine words at Y40082..40102, followed by110 original exponential
words at Y4696D..469DA. The strict loader rejects malformed/trailing data and
publishes only a complete candidate. Resources must be the authenticated
original extraction; arbitrarily fabricated coefficients are not qualified.

Root authorized a narrow DSP Lab extension in its isolated campaign checkout:
`runtime_fixed_interpolation.hpp`, with
`interpolateSigned24Accumulator(first, second, fractionQ23)`. It retains every
MAC bit, returns a signed64 accumulator with24 fractional bits, and has no
implicit transfer, table/address policy or cadence. Virion composes it with
existing shared floor/saturating integer transfers. No generic interpolation
kernel is copied into this plugin. Shared delta is relative to staged tree
`88aba89ea112135289666bc155fe00ad7268ede4`; publication and immutable consumer
pin remain the root integrator's responsibility.

## Cadence and downstream publication

Call `service` once per original owner visit with the actual Y4856B. It does
not invent a per-sample rate, PPQ, host tempo or constant16-frame schedule.
P5648D services AMP, FILTER, ENV3, ENV4 and then LFO1. P564A7 calls P35C and
P564A8 publishes its A result to YC. P564AB services LFO3, then PC79 and P37B
run later callbacks. Thus the voice gain/matrix consumers need the appropriately
post-matrix YC, not a pre-matrix floating source. Original source IDs21..23
and29..31 require their separately recovered bipolar/unipolar ownership; they
must not all alias this component's A result. Agent029/root own integration.

## Verification and retained failures

Final ordinary and UBSan runs both report successful **oneMMU** mapping and
exact agreement, with seed280035 and zero numeric tolerance:

- 100000 independently seeded service visits over the three callbacks, all
 contour branches, shifts0..7, ordinary/envelope flags, signed raw phase/history/rate
 and offset words; all six state words and A1/B1. Includes explicit triangle
 equality and explicit contour0/400000/7FFFFF cases.
- 20000 initializer cases over modes0..3, negative/zero/positive triggers,
 negative/zero unshared owner control, flag combinations, raw note/keyfollow,
 histories and jitter; all six state words.
- 32768 persistent source visits after128 independently initialized states,
 checking all six words and original A1 every visit.
- Native focused lifecycle/rejection/resource test passes at O2 with strict
 warnings, and with UBSan.

Early sandbox runs printed `shm_open failed, err1` and are not the valid mapping
qualification. A persistent probe first failed because its original Ydescriptor2
still contained the preceding random case's phase offset. Writing the declared
zero offset explicitly corrected the probe; no DSP workaround was introduced.
Earlier arithmetic development corrected the short-immediate phase cap and the
negative-contour sine branch's distinct final transfer. Their final original
checks cover these branches. An explicit contour0 endpoint case also caught
a missing original saturated B-to-Y0 transfer; this was corrected and both
ordinary/UBSan original cohorts rerun successfully.

DSP Lab full Python suite passes166 tests (three skipped), and all19 CMake
tests pass. Wheel/sdist builds pass with explicit local-source
PYTHONPATH and the documented macOS SDK CPATH. Initial attempts used the old
installed DSP Lab and/or lacked standard C++ headers; failure receipts are
retained. CMake initially was absent on PATH; the existing virtual environment's
CMake is used for final CMake validation. The first installed-header check
called a nonexistent `include_dir` API; the corrected clean-venv check uses
`get_include`, disables source PYTHONPATH, verifies both archives contain the
header, installs the wheel and compiles/runs the example from installed headers.
See private shared/package receipts for command exits and verified cleanup.

No full reference instrument observer/render ran: no twoMMU, live512-word
program readback, golden/repeat/observed audio or zero-fault full-device claim
is made. No actual MIDI dispatch/event-grid or complete initialization ownership
is established by these component cohorts.

Private reproduction recipes, scalar receipts and source/input hashes are in
`private/ti2-completion-100/agent028/` of the root integration checkout. Each run
uses DSP Lab `audio_workspace()` and deletes owned binaries/extracted resources
on completion. Private original resources remain only as reproducible inputs;
no generated audio is retained. No commits, push, installation or device action.
