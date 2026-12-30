# Investigator087: literal waveform-cache FFT and band publication

This delivery implements P5FCA2 frequency-array construction, P5FD0D's literal
fixed-point FFT, all authored band copies and the frame-completion branch through
P5FD05. It composes investigator086's actual packed-spectrum, metadata and
workspace producers. It does not replace the algorithm with a floating FFT,
construct missing decoded data or infer scheduler/resource events.

## Native API and ownership

`ti2_wave_cache_fft.hpp` lives in `virion::ti2::wave_cache::fft` and reuses086's
`Space`, canonical external-memory key convention, signed24 validity and statuses.

- `Registers` contains actual full56 A/B, signed24 X0/X1/Y0/Y1 and stored24 R/N/M
  registers. Unconsumed register values are preserved; no default physical port,
  cache address, frame argument or scratch predecessor is synthesized.
- `transform(Read, actualRegisters, actualSR, Scratch&, Plan&)` implements the
  original FFT with exponent in actual Y1. Qualified exponents are3–9; actual
  M2 is linear and actual Y16 is1. SR scaling, biased-rounding and16-bit
  compatibility bits must be clear. Other defined caller register policies are
  retained. Unsupported or malformed input is rejected explicitly.
- `produceFrame(Read, actualRegisters, actualSR, Scratch&, Plan&, FrameResult&)`
  starts at actual R3's authenticated band recipe. Its frequency construction
  consumes the real decoded spectrum, including final prefetches and the
  separately preserved Y midpoint. It follows up to10 authored bands and
  publishes the exact duplicated boundary word for each band. The production
  metadata supplies real cursors and geometry; this API does not compile them.
- `FrameResult` returns band count, decoded/output cursors, remaining frames and
  `nextEntry`. `0x5FCA1` means the original scheduler budget checkpoint;
  `0x5FD06` means the actual workspace restore and deferred-release continuation.
  Neither budget admission nor DMA completion is invented.
- `Scratch` is preallocated transaction storage for the fixed3584-word low-bank
  workspace and the ordered journal. It reloads real backing words and is not an
  independent authoritative waveform cache. `Plan` has a32768-entry journal,
  sufficient for the qualified firmware maximum19993 stores per frame, and
  returned register values. `staged(plan, space, address)` returns only a partial
  staged lookup. Untouched addresses remain absent.

The reader returns an optional signed24 word for actual X/Y memory. The
external interval20000–BFFFF is physically shared; low on-chip X/Y banks are
distinct. Every store requires backing. Reads never turn missing memory into a
successful zero. Complete fallible work occurs before the output plan/result
is replaced. Processing performs no I/O or allocation and does not publish
backing memory. The caller validates and publishes journal entries in order.
There is no added audio buffering; cache scheduling remains an explicit owner.

The FFT preserves original grouped full56 arithmetic, convergent MACR rounding,
limiting data-bus transfers, normal circular windows, reverse-carry twiddle/output
addressing and actual prefetches. Twiddles come from the authenticated firmware
workspace producer; native code performs no trigonometric table synthesis.

## Shared dependency

The missing generic reverse-carry address update belongs in DSP Lab's
`runtime_addressing.hpp`. The separate helper patch adds the checked stateless
`advanceBitReversedAddress24(address, signedDisplacement, direction)` API while
preserving existing circular addressing. Carry/borrow propagates from bit23 to
bit0 using the stored24 displacement. It has no allocation, memory policy or ring
inference. Its isolated development base is034a2c5; root's later published
cfa5e04 divider change is a separate dependency. Publication and a final immutable
consumer-pin replay remain pending for the new addressing helper.

## Exact qualification

The maintained `research/check_wave_cache_fft.py` gate passes O2 and O1+UBSan.
Each build performs365,203,471 exact original comparisons:

| Cohort | Exact comparisons | Scope |
| --- | ---: | --- |
| Original AGU | 1,572,864 | 32768 add/subtract contexts,16 retained steps each, R/N/M |
| Literal FFT | 926,016 | 224 cases, exponents3–9, generated and authenticated twiddles, all low banks and registers |
| Frame continuation | 50,464,384 | 64 contexts, all4 actual geometry recipes,16 decoded/output aliases |
| Joined actual cache data | 312,240,207 | All99 packed resources,1014 actual frames, workspace → decode → metadata → every FFT band |

The joined actual pipeline retains14,946,704 ordered stores, at most19993 per
frame. It compares complete X backing, the low Y banks, allocator/metadata and
final cache payloads against genuine-MMU firmware execution. It explicitly
admits each frame at the original budget boundary and stops before final
restore/free; it is not a scheduler timing or hardware claim. Native tests pass
for complete register preservation, pre-publication memory isolation, late missing memory, bounded-capacity failure, independent copies,
continuation geometry and zero processing allocations. Original stderr is empty
and the maintained gate rejects faults, MMU fallback and malformed-modifier
warnings. Sources remain frozen during each final gate; temporary workspaces
are removed afterward.

## Retained fixture corrections

The first shared reverse-carry example used stride1 for a complete bit-reversed
walk. The correct stored stride is800000 (signed minimum); the independently
checked recurrence itself was unchanged. An original-address checker initially
failed strict signed/unsigned compiler warnings and was corrected before running.
A generated FFT register-preservation cohort initially assigned undefined unused
modifier policies, producing emulator warnings despite matching values. It was
rejected for clean-reference promotion; defined policies replaced that fixture,
with no DSP change. A native capacity-negative recipe initially placed a zero
terminator after its first band, so successful processing was correct. Fixing
its recipe to request10 bands produced the required atomic capacity rejection.
Small scalar failure recipes/hashes are retained privately; generated raw data,
binaries and disassembly are not public artifacts.

## Remaining integration

This delivery does not complete ordinary patch playback, source graph compilation,
complete cache service scheduling, pending-source admission, DMA timing, voice
quality/outer Unison, host/render integration or hardware qualification.
Investigator086 owns the actual workspace restore/deferred release and cache
service state;085 owns symbolic source compiler binding. The final consumer must
use their canonical owners and a published immutable shared-addressing revision.
