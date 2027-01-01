# Native TI2 key scaling and interval profiles

`ti2_canonical_key_scale.hpp` implements actual53285 initialization,53292 note-on,
532AF note-off,53301 amount production and53319 control reception. The existing
cold-default catalog now calls this owner for53319, removing its duplicate
body. The actual program-message owner is also qualified with this native
receiver. Full physical note/voice activation and ordinary fallback-free
streaming remain open.

The owner generates the original128-key identity map, initializes the three
12-word histories, counts duplicate pitch classes, updates the live note mask,
normalizes it, reads the actual family/row descriptors, rotates the selected
12-word interval profile with the real M5=11 addressing, restores M5 from M0,
and applies the original signed fixed-point amount law. Released notes preserve
the firmware's history/recompute rules; a chord or scale is never invented when
its physical resource words are absent.

## API and state

```cpp
auto status = canonical_key_scale::process(
    entry, registers, read, writes, maximumVisits);
```

The owner uses the existing full represented State: unsigned24 R/N/M, signed24
data words and signed56 accumulators with24 fractional bits. The caller supplies
actual current key counts, mask, family and interval resources, scale amount,
register modifiers and MIDI/event inputs. It reads pending journal words before
backing RAM. X/Y aliases, prefetches and the original returned scratch words
remain explicit. The MIDI cohort covers all128 pitches; arbitrary malformed
resource graphs or other DSP arithmetic/status modes are not implied by that
coverage.

Registers and ordered writes commit together. Invalid input, missing words,
unsupported addressing, capacity or dynamic-scan-budget failure preserves both.
The budget limits pitch reduction and mask normalization; fixed128/12-word
loops remain the original bounded operations. It is not a host/sample/CPU clock.
The owner allocates no memory, publishes no RAM directly and invokes no firmware
or external callback. DSP Lab supplies the maintained raw56 shifts, conditions
and original AGU policies through the unchanged immutable dependency pin.

## Original qualification and caller joins

The maintained original check compares independent native and unmodified TI2
FORCE_INTERPRETER/MMU memory, all represented registers, stack/loop balance and
pending-interrupt state through three retained visits per scene. The first640
scenes preserve the initial eight-pitch stress cohort; the additional640 cover
every note-on and note-off pitch from0 through127. Inputs include inactive,
single-note, sparse and full12-bit masks, duplicate counts, cold initialization,
positive/negative/full signed24 amounts, both modifier profiles and actual live
firmware family/interval words.

Both optimized and sanitized final direct comparisons pass:

- 1280 scenes,3840 retained visits and4026635520 exact checks, maximum error0.
- 988 visits writing profile history,854 key-map initializations and1678 mask
  publications; maximum195 ordered writes.
- All128 note-on/off pitches and all five actual entry positives required.

The uncut52F34 cold-default catalog also passes after its53319 binding changes:
769 callbacks,775 stages,43362 boundary checks and2359317 final exact checks in
each build. Its existing loader/control-leaf and PeripheralsNop fixture remains
explicit; this does not supply a complete independently clocked device boot.
The checker now authenticates the matching interpreter source/archives and
CMake configuration for this binding run as well.

The program-message follow-up preserves the preceding704 scenes and adds128
with actual53319 receivers. Each final build passes832 scenes,2496 retained
visits and2617313088 exact checks, including231 actual53319 PC positives. The
existing native control body runs through the real zero-code tail-receiver
path, including selected/current/loaded program cases. Reference handlers and
code are not patched or replaced. The original576 MIDI mirror/fan-out cases
remain present; the new key-control cases separately qualify direct program
message reception, not complete incoming note dispatch.

Native contracts check literal key maps, masks, counts, profile rotation,
amounts, duplicate on/off history, provisional event state, zero processing
allocations and early/late/missing-word/capacity/budget/input rollback. Actual
boot/global-frame/program-message/control-ingress contracts pass in a fresh
five-target optimized build. Sanitized direct, boot and program-message tests
also pass. See the [scalar receipt](../validation/ti2-native-key-scale.json).
The full304-target native gate and19-check MPC host gate precede this additive
owner/binding; no full305-target rerun or new hardware/CPU result is claimed.

Run `research/check_canonical_key_scale.py` with the supplied firmware,
original source/build and `--force-interpreter`; add `--boot-binding` for the
uncut cold-default caller and `--ubsan --asan` for sanitizers. The expanded
program-message join uses `research/check_canonical_program_messages.py`.
Each receipt path must be fresh. Private firmware/working images and disposable
builds are removed by DSP Lab; scalar/provenance, compile-failure and promotion
receipts remain local.

The initial candidate had a compile-only shared-shift return-type mismatch and
a fixture hexadecimal-token spelling error. Those fixes changed no numerical
law. Its early native contract covered only zero control and missing input;
final maintained-source qualification includes the complete contracts above.
Complete SR/SSL, interrupt epochs, physical note/voice joins, ordinary source/FX
replacement, full-preset parity and desktop/ARM/device qualification remain
separate requirements.
