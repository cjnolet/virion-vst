# Agent029: Engine word consumption and original vector context

Actual investigator `/root/agent029_engine_word_bus`, exclusive slot-c,
staged baseline tree `c50f5be3f98450adcd7d7175b21bdcc082059dd4`.
The existing matrix/controller integration is preserved. Multi and external
audio are excluded. No Patch, importer, effects, schema, wrapper, build or
shared DSP source is changed.

This is **partial integration**, not completion of the requested original
Single renderer. Engine now actually emits literal recovered filter words
into the original per-voice gain/ring consumer. Its original visit inputs
remain explicit. Normal MIDI does not yet produce all those owners, and the
word ring is not substituted for the existing native FX/audio output.

## Actual Engine consumer

`ti2_engine_word_bus.hpp` owns bounded native slot storage and one explicitly
supplied original stereo graph ring. `Engine::setTI2WordBus` receives the
private pan coefficients and literal initial rings during idle setup. It
does not infer initial ring state from silence. Each active native slot/lane
is explicitly bound to original `History` through
`initializeTI2WordVoice`. Native slot/generation identifiers protect storage;
they are not claimed equivalent to the original 55 physical voice slots.

`armTI2WordVoiceVisit` receives literal original `voice_gain::Controls`,
voice level, source-ramp control, graph pointer, voice-dirty word, vector
context, X54139 and source offset. Actual scalar and paired Engine filter
rendering feeds signed24 `Filter::processWord` outputs into this owner
**before** division by2^20 or multiplication by native pan, AMP, velocity,
punch, modulation, tails or voice sum. A complete vector invokes the existing
corrected `processAndAccumulate`: old trace targets seed interpolation,
new left/right history supplies the target, and each voice transfers/rounds
into the original ring independently. Native floating gain is never inverted
or used as the original control. Source vectors edited by the original dirty
callback remain available for inspection.

`takeTI2InsertWords` performs literal stereo 64-word copy/clear from an explicit
aligned ring offset. Incomplete visits reject draining. No float bus is
quantized back into words. The API does not apply calibrated `virusPatchVolume`,
CC7 compatibility ratios, a limiter, a guessed factor8 or fitted gain.

Unsupported topology, changed native generation, an absent next visit and
invalid inputs are explicit states/rejections. Split graph50201 rejects the
ordinary armer. Setup allocates; visits, rendering and word draining allocate
nothing. Native panic invalidates bindings without asserting that an original
ring or owner history was reset at that event. Worker banks do not silently
copy this original owner.

Current source admission is specifically a **first-filter boundary
intervention** at the native ordinary serial first-tap endpoint. It preserves
an actual recovered F1 word; it does not prove that this is the original final
X:C00 word. Complete original final-source routing is a separate upstream
gate. Native audio continues through its existing path unchanged. This stage
API is operational inside normal Engine rendering, but is not an enabled
whole-instrument original mode.

## Exact vector producer

`ti2_voice_vector_context.hpp` ports P530C4..530E0 from actual original
Y55FD9/Y55FDA/Y56267 and integer Y16=1:

* selected exponent=min(graph exponent, voice exponent limit);
* Y4856F=gain shift=selected exponent, Y4856C=2^exponent;
* Y4856D=partition length−1, Y4856B=envelope shift=exponent−2;
* Y4856E=half partition length, Y48570=remaining partition count;
* initial M6=complete graph length−1.

The parallel stores use the accumulator **before** their paired subtraction.
This is why ordinary 16-word partitions have gainShift4 and envelopeShift2.
P530E1 clears Y48571 and installs the partition modulo. P530E7 advances that
literal source offset. The implementation deliberately does not emulate R6
modulo addressing or invent an owner service clock. It admits existing gain
kernel bounds of4..128 words within actual64..512 graph spans.

P530F5 independently reads global Y28/Y29. The original global64/6 context
gives gainShift6, envelopeShift4, modulo63 and halfFrames32, preserving the
voice partition count and source offset. Adaptive Y2A/Y2B must not replace
these global words. Ring addressing retains P10D2's one-subtraction reduction
of X54139+source offset rather than hiding arbitrary inputs with `%`.

## Additional recovered ownership boundaries

P5340B scans55 physical voice rows looking for Yvoice2C=FC0000. Fresh
admission writes X49238=010000. Singleton P533D5 initializes Yvoice30=0.
These facts do not establish the complete allocator or event phase.

The saved scheduler work bank is **21 words**, DO immediate `$15` hex,
X1F77..1F8B inclusive. P5441B loads it; P54426 stores it through X54135;
P5442F zeroes and allocates it. Fade X1F86 is at index15 decimal. P544A3
writes original Y17 on fresh active construction, whereas P54683 writes0
for the prepared/silent branch. State4 P543E2..43F2 subtracts
`0x20000 << min(6, adaptiveY2B)` and clamps0, runs under a changed P181
profile, then restores the adaptive profile. Forcing unity for every voice
would lose this actual saved work state. X1F86 is distinct from the program
common gain X1F6E.

P563EC checks the saved X1F84 release decision before changing AMP and other
descriptor pointers. MIDI note-off is not proved equivalent to this event.
AMP fractions/timers, exact LFO2 initialization sources, post-matrix Y7/YC,
source dirty state and original retirement must come from their real owners.
Native `VoiceState` doubles and its quiet release rule cannot supply them.

Final source callback investigation found P938/A05 coefficient-selected F1
processing, P98D/9C3/9DF F2 dispatch, and negative-balance P501D6's coupled
X/Y weights and S1-scaled filter pipeline. The existing double
`serialFilterOutput` cannot be promoted to this original final source by
inspection. These findings and API handoffs were sent directly to agent030
(final word routing) and agent031 (actual work ownership). The raw controls
raw10/90/188/189/506 retained in Patch do not alone prove dynamic ownership.

## Validation and limits

Original instruction checker, seed290057:

* 65,536 valid graph/partition contexts;
* 1,221,082 literal partition advances;
* 4,096 global64 contexts preserving unrelated words;
* 3,126,196 compared words, maximum error0.

The final checker prints one successful MMU mapping and no emulator fault.
This is a component interpreter result, not a full two-DSP boot/audio or
512-byte program readback qualification.

The actual Engine test uses authored synthetic filter/pan resources, not
extracted original audio. Twenty-eight runs per build cover1/2 notes,
Unison1/4, scalar/paired-lane/independent-note policies, host blocks1/7/16,
actual nonzero literal source capture, exact per-voice gain/ring results,
copy/clear, missing visits, topology rejection, panic and native generation
changes. Complete output word vectors agree across those native dispatch
and callback policies. The native floating audio remains bit-identical to
the corresponding ordinary Engine. Rendering makes zero allocations.
O2 warnings-as-errors and UBSan pass. Existing paired-filter, matrix Engine,
voice-gain and two-pass tests also pass.

No complete original audible graph is claimed. Required next integration is
030's original final source, 031's actual work/event/retirement producers,
025 AMP/028 LFO2/post-matrix source ownership, retained program owners and
the original word FX path, followed by027's actual postmix/output node.
`processEffects`' current floating highpass bridge remains unqualified for
that endpoint and is not used here as an original substitute.

Private receipts/recipes, source/input hashes and retained failed-attempt
notes are in campaign `private/ti2-completion-100/agent029/`. Firmware SHA256
is `8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
The initial sandbox interpreter's shm_open failure is retained separately;
the successful-MMU rerun supersedes it. An initial short build timeout and
two unsettled native fixture failures are retained; the fixture was corrected
using existing prepare semantics without changing runtime gates/arithmetic.
DSP Lab workspaces remove owned executables/objects and verify cleanup.
No firmware, extracted table, audio, install, device action, commit, push or
child investigator is included.
