# Agent043 — dispatched envelope/part descriptors and external voice storage

Actual investigator `/root/agent043_part_control_producer`, exclusive slot-c,
staged baseline `19738ca6f1a5e28da01505b718e45480772e8ac2`. Seven new owned
source/test/extractor/report files only. No Engine, Patch, existing source,
filter, effects, schema, build, shared DSP, installation or device changes.
Single internal synthesis only; Multi and external audio remain excluded.

This supplies executable original receiver laws and persistent descriptor
ownership, not a completed raw512 program producer or automatic whole renderer.
It also corrects the prior proposed expanded X-to-Y copy: ordinary expanded
records are already shared external X/Y memory.

## Actual memory ownership

P52F53 duplicates the original59-word template at45C80 into55 ordinary records
with stride3B. P52F61 writes physical Xvoice2B with45C80+i*3B and expanded+32
with50+i*32. `ExpandedPool` reproduces the records/back-references and exposes
the exact physical-pointer mapping. Installing that pointer in a separate
canonical physical owner remains its adapter's responsibility.

OsTIrus's actual `dspSingle.cpp` configures shared external memory at20000.
All these expanded records are above that bridge. `Expanded::readX` and
`readY` therefore refer to the **same**59 cells. P4FE9A's X12/X14 stores are
immediately the Y12/Y14 values read through expanded R2 by P938/P98D; no copy
or interpolation is needed to create them. This is distinct from part R4:
P1D6 gives external parts a separate169-word Y target segment. The fields
named `ownerY14`, `ownerY15`, etc. by agent038 are part Y(R4+offset), not
expanded cells. Only `scale11/offset11/scale13/offset13` come from expanded
X11/Y12/X13/Y14.

P56046/P56052 are a different genuine transfer:100 interleaved external
physical-voice words to/from50 internal X/Y pairs atB59. The maintained
pack/unpack functions preserve this exact ordering. They do not copy ordinary
expanded X into Y or assert that temporary rebuilt physical storage is the
ordinary canonical55 bank. Array offsets must be inside the stated records;
callers supply actual stable ownership and serialize access.

## Twenty original dispatched receivers

`EnvelopeOwner` implements AMP raw59..63, FILTER54..58, ENV3336..340 and
ENV4341..345. Every call validates its original callback identity against the
existing private512-receiver metadata. Values are actual **dispatched** Q16
words, including fractional values, in0..7FFFFF. The original ordinary SR0
control phase is the arithmetic domain. Existing Smooth ingress/replay still
owns when a callback runs; authored queued targets are not audible inputs.
Unsupported ordinals reject without native-envelope substitution.

The owner uses the private attack33/decay37/sustain33 curves, original
six-descriptor templates for all four banks, and actual global rate484B5.
It ports the amplitude attack, three filter-style attacks, falling coefficients,
amplitude versus linear non-amplitude sustain laws, and the two-sided sustain
slope. Interpolation retains original fractions until their actual word
transfers; endpoint overflow, negative-floor transfer, the zero attack special
case, exact neutral slope and unchanged neutral-slope target are preserved.
The raw filter slope/release X/Ypart94 words also survive. There is no guessed
millisecond conversion, normalized native envelope or integer-byte rounding.

B12..B19 are **one executing-DSP shared descriptor bank**, including B16/B18.
`Globals&` owns that bank across all four envelopes and retained old/new parts;
part initialization never resets it. Each sustain/slope receiver updates the
actual common descriptors. Snapshot binding publishes the same current shared
bank into every source descriptor view. A live sustain edit scans all55 actual
physical part identities and retargets only the matching envelope pointers at
the part slope stage or B16..B19. Source state is passed by stable reference;
levels, timer fractions, unrelated banks and other-part pointers are retained.
The original481AA notification word and saturated55FE4+201 store are retained.

`PartSnapshot` represents actual logical Xpart/Ypart words from-$40..+$128.
Its external adapter splits the two consecutive169-word backing segments.
`publishEnvelopes` is an explicit join from this descriptor owner;
`sourcePart` reads all four banks plus the literal three LFO descriptors,
LFO3 fade, filter-repeat and matrix gates. It never constructs missing LFO
controls from native knobs. `filterInputs` binds actual part X/Y, source
Y8/YB/YC and the canonical expanded aliases into agent038's producer.
`initializeFilter` commits agent038's P4FE9A outputs directly into that same
expanded record. Snapshot publication belongs before any separate matrix
working modification; it must not overwrite a later matrix result.

## Qualification and retained failures

The final published-DSP-Lab69f0dfb run uses original OS5.1.7 instructions in the
OsTIrus interpreter, one successful MMU mapping, no stderr and zero word error:

- 65,536 receiver cases, including every byte for all20 receivers at both
 original3E8000/4406F7 rate words, fractional controls, endpoints, neutral slope,
 signed descriptor words, notification saturation and all55 sustain identities;
- 256 complete55-record template/back-reference initializations, checking both
 original X/Y views and an explicit write-through alias control;
- 4,096 physical100-word unpack/pack pairs;
- 2,048 continued source visits across256 scenarios: dispatched envelope
 controls, projected original part/LFO descriptors, actual P5648D sources,
 live sustain changes, a declared release-pointer intervention, then P938 and
 P98D with the distinct actual part-Y and shared expanded contexts.

**21,498,368 compared words**, maximum error0. The continued cohort compares
all seven source outputs, both five-coefficient X/Y banks, cutoff and resonance.
It uses all three qualified deterministic LFO waveforms, contours, phase offsets
and ordinary/envelope flags. It is a component composition with explicit source
entry state and globals, not proof of fresh-note allocation, whole patch sound,
automatic release timing, two-DSP boot/readback, MPC/ARM performance or hardware.
Native O2/warnings-as-errors and UBSan pass shared old/new-part descriptor
publication, missing-source rejection atomicity, metadata/resource failures,
projection distinctions, parser bounds and zero processing allocations.

Retained initial failures were a533-byte parser incorrectly passing the entire
payload size to a32-bit header reader, and a checker using the24-bit A2 setter
rather than initializing the complete56-bit accumulator. The latter left a
stale negative extension and produced an invalid raw0 sustain fixture. Correct
full-accumulator setup and validated register writes resolved it. No native
arithmetic tolerance or original gate was relaxed. Superseded successful
receipts are retained separately from final-source qualification.

DSP Lab `69f0dfbd2f60086074c1f6837e28a5ae7e06eb76` supplies signed24 wide
interpolation, integer transfers, word formats, provenance and temporary
workspaces. Virion retains coefficient laws, memory topology and acceptance.
No reusable interpolation/filter/workspace implementation is copied here.
Temporary seeds, compilers, executables and generated resources were removed by
DSP Lab and verified absent. The small private setup inputs and receipts are
retained under campaign `private/ti2-completion-100/agent043` for integration;
no firmware, extracted table, snapshot or audio is published.

Reproduce the final component qualification with the consumer's pinned Python:

```sh
python research/check_part_control_owner.py --firmware /path/TI2.bin \
  --original-source /path/gearmulator --original-build /path/build/reference \
  --output /private/fresh-part-control-check.json
```

`research/extract_part_control.py` writes the separate private setup resources;
its output is intentionally excluded from the patch.

## Remaining producer work

Full512 receiver dispatch, LFO descriptor setter laws, matrix working effects,
full source/oscillator generation, global scheduling/resource ownership and
normal Engine integration remain open. Actual next LFO receiver entrypoints:
raw67..73/146 use P4F731..761; raw79..85/147 use P4F766..799;
raw135/136/137/138/141/149 use P4F79E..7BC; raw507 uses P4F6D3.
Descriptor bases are part-$27/$1F/$17: Xbase rate/X+1 callback; Ybase contour,
Y+1 flags, Y+2 offset and Y+3 clock. These are leads, not implemented laws in
this patch. Existing source/global owners must still supply true service phase,
shared-noise history and supported matrix/clock ownership.
