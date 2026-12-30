# Investigator074 — original Classic Chorus1

This change implements the **Classic selector1** audio program at P50BB1,
selected by raw103/table56E10 through wrapper56E30, body56E36 and node56E20.
Selector0 is the authenticated empty graph. Selectors2–6 are distinct Vintage,
Hyper, Air, Vibrato and Rotary programs; they remain separate work. This is
component and explicit-word-API qualification, not complete MAIN playback.

## Recovered behavior

The actual PART owns LFO state51–53, descriptor54–57, left/right Y-space
allocation cursors X58/Y58, delay histories X59/Y59, base delay X5A, feedback
Y5A, effective depth X5B, raw depth Y5B and dry/wet X5C/Y5C. The original
allocator requests2048 words and divides the allocation into two1024-word
normal circular regions. Setup must provide the actual allocated, populated
memory and retained cells. This change does not fabricate allocator success,
DMA completion, zero memory, phase reset or an initial delay history.

The exact64-word channel preserves the initial interpolation,63-step loop,
separate terminal iteration, full56-bit accumulator operations, B1 logical
shifts, circular AGU corrections and transfer saturation. The left channel
uses the full P00312 return accumulator before negation; the right channel
uses its separately transferred word. These are different boundaries when
the callback returns a fraction. Every original LFO callback family and all
eight explicit partition shifts are exercised. No normalized rate, geometric
waveform replacement, extra sample delay or native trigonometry is introduced.

P50C85 clears only X(PART+58), preserving Y58 and all other part cells.
P50BAC separately publishes the original triangle callback334 at XC87.
The explicit owner retains its phase, rings and histories across old/new graph
visits; graph construction, MIDI note-off and panic do not imply this setup
constructor. A selected Classic node without a restored owner requires the
actual `ImmediateNull{Y5C,X58}` proving P50BB1's zero-sum return. Unknown or
non-null unallocated contexts reject explicitly.

The raw104/111 publication-only producers and105–110 mix/rate/depth/delay/
feedback/wave producers preserve their actual566xx cells and481AA notification.
Rate uses the existing original LFO lookup, including the predecessor4696C
for fractional upper-end inputs. The mix producer retains its expanded A
through bipolar conversion; limiting it one transfer early produces a wrong
raw127 endpoint. Producers take actual raw Q16/Y0 coordinates; complete
frontend dispatch/timing remains a separate canonical control-owner concern.

## Canonical heap and transaction

External Y-space aliases the same physical aperture as external X-space.
The Chorus stage journals all128 stores. Positive Classic Delay reads its
own writes, then the earlier Chorus journal, then the canonical aperture.
Reverb reads its own newer stores, earlier Delay stores, earlier Chorus
stores and finally the canonical aperture. Earlier stores are also applied
in order when a later effect restores its owned ring from the aperture.
No ring is published during staging. POSTMIX success commits Chorus, Delay
and Reverb in execution order, then refreshes affected cached rings.

`classic_delay::Context::priorWrites` is a borrowed pointer valid only during
that serialized synchronous visit. The runtime supplies the actual staged
Chorus journal and clears the pointer from returned contexts after commit.
No journal pointer is an independently owned or persistent memory image.
A Chorus/later-effect combination requires the same canonical aperture;
missing/mismatched apertures reject. Comb currently has a different explicit
ring owner, so simultaneous Comb/Classic Chorus requires the later canonical
Comb integration; this component rejects that unsupported composition.

The lower-level channel kernel mutates caller-provided scratch. A missing
neighbor or missing write journal can stop that raw kernel after scratch
mutation. `Graph::process` is the atomic public vector boundary: caller audio,
context, live graph and canonical heap remain unchanged on failure.

## Exact qualification

Both O2 and O2+UBSan pass **43,137,408** exact checks in each of the generated
and actual-rate cohorts, with zero maximum error, zero emulator faults,
genuine MMU memory and empty stderr. The actual-rate cohort replays16 captured
44.1/48kHz contexts spanning both original DSPs. These are captured executing
rate cells, not a claim of full Chorus program capture or whole-preset parity.

| Cohort | Exact comparisons |
| --- | ---: |
|16384 channel contexts, audio/ring/delay history |17,842,176 |
|4096 full constructor footprints and bootstrap callback |2,961,408 |
|262272 raw/fractional contexts ×8 producers |4,983,168 |
|4096 retained stereo visits, seven waveform callbacks, shifts0–7 |8,945,664 |
|64 ordered Chorus→Delay→Reverb heap/audio cases |8,404,992 |

The heap cohort compares every word in a131072-word aperture except the two
explicit live output buffers, whose audio is checked separately after each
stage. Its physically distinct aligned allocations still interact through
original neighboring accesses. Removing Chorus forwarding discriminates all
64 Delay and64 Reverb cases. No fitted gain, alignment or compensation is used.

Ten native suites pass in both builds, plus the new test's explicit original
resource mode. Its no-argument mode uses clearly identified synthetic contract
resources. The new native fixture covers typed before-HP admission, missing
resources/contexts, late POSTMIX rollback/retry, retained old/new graph sharing,
copy isolation, skipped prefixes, canonical heap publication and320 visits
with no processing allocations. Existing Delay, Reverb, common/primary/rate
distortion, Comb, Cabinet, FX globals and word-output tests remain passing.

The final immutable dependency is DSP Lab
`034a2c5e5a0253810a9564d0ea55ba8e38944d13`; final qualification uses only its
installed headers. Shared signed-word transfer, interpolation, exact AGU and
fixed write journals remain in DSP Lab. Virion owns the Chorus algorithm,
control mapping, state, private-resource extraction and original oracle.

## Separate omitted MAIN subchain

Recovery identified a literal MAIN node that the earlier selector-only plan
omitted: **P5654E contains descriptor56388**, between distortion56548 and
Chorus5654F. Its wrapper5638E sets M6=$3F,N6=2, then calls:

| Site | Target | Identity |
| --- | --- | --- |
|56397/56398 |51161 |Vocoder, excluded when actual PART X93=0 |
|5639B/5639C |50773 |Original EQ |
|5639F/563A0 |509D6 |Original Phaser |

51161 is **not** the legacy distortion already implemented in56B80/56BD5.
Raw167's callback5143E stores A to X(PART+93) at5143F/51440; the OsTIrus
parameter description names page113,index39 “Vocoder Mode”. The parameter
JSON SHA256 is
`20948617aad8fae7fcc74839b2c7092205becc187b85e0a27fd4089556547370`.
The extractor authenticates these call/site words and the receiver binding.
The initial private “possibly legacy distortion” identification was rejected;
no extra distortion pass was added. Exact EQ/Phaser and explicit vocoder-null
admission belong to the following investigator. Existing floating processing
does not establish that this omitted original subchain is complete.

## Retained failures and limits

The private receipts retain the one-word raw127 mix error and its full-A fix,
an unbounded raw channel context that exceeded the initial owned-ring-only
model, a native fixture with an unmatched successful-null warmup, and the
Reverb mode3/feedback0 null that initially yielded only43/64 positive forwarding
controls. Positive feedback now discriminates64/64; the null remains documented.
A random constructor-footprint test also poisoned X(PART+126), the control
frontend descriptor pointer. That attempted reference emitted memory faults
and is rejected. The corrected producer fixture explicitly supplies a null
frontend descriptor and neutral frontend globals, and all final original runs
pass the maintained diagnostics checker. The fault log was reduced to counts,
hash/size and short diagnostic excerpts; bulk dumps were removed.

Missing modern Chorus variants, omitted EQ/Phaser, general Comb canonical heap
ownership, full allocation/bootstrap/control scheduling, ordinary streaming
playback and MPC/device qualification remain outside this bounded result.
Root's newer Raw511 stage must add Chorus as its final earlier-write source
(after Reverb and Delay), validate the shared aperture and refresh Chorus after
Raw511 commit. This agent's baseline predates that stage; merge notes identify
the precise integration without duplicating investigator073's implementation.

All firmware, extracted resources, seed maps and reference contexts remain
private/ignored. Temporary binaries, compiler/analysis intermediates, raw
linear disassembly and redundant overlays are removed after the receipts and
focused patch are exported. No commit, push, installation or device action is
performed by this investigator.
