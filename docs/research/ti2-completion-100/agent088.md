# Investigator 088: original source descriptor compiler

`ti2_descriptor_compiler.hpp` implements the original 54C07 descriptor emission,
54C2A reference census, 54C72 physical scalar/vector storage and 54D3F global
initialization for the authenticated source model 0–7 epoch. It composes the
085 binding producer and 089 actual P-code relocation callback. The constructor
catalog covers all 32 source constructors, including their interleaved argument
reads/stores, literal short immediates, conditional fixups and actual stop node.
This component does not establish completion of normal instrument playback.

The emission loop calls actual source wrappers and 57DFB/57DC4 binding stages.
A runtime word at or above 4F000 requires the real relocation callback; the loop
then re-reads both the runtime address and constructor. Missing code, memory,
allocation or an unknown constructor/handler returns an explicit failure.
There is no successful fallback descriptor, fabricated allocation or selected
replacement source. Positive literal 1F03 remains 7939 in the final Simple
Grain/Formant fill node; it is not dereferenced as X:1F03 or replaced by zero.

The census preserves utility classes 0, 1 and 7 as their actual RTS 101 no-op
handlers, deduplicates global definitions and decrements scalar/vector reference
counts. The physical pass reserves `(1 << actualY2C) + 32` words per vector.
Negative reference counts retain occupied rows. Scalars reuse only size-one
rows; vectors can reuse larger eligible vectors. The actual F83/5B702 markers
force fresh scalar rows until F8D/5B714 clears that mode. Constructors do not
clear reusable payload tails: those remain the caller's canonical memory.

## API and ownership

All addresses and sizes are DSP words, not bytes. `Word` is the existing signed
24-bit storage type; address bits retain their original unsigned 24-bit form.
`read(address)` returns an optional canonical X word; `writable(address)` states
whether the caller owns a writable X cell. Every operation forwards staged
stores through the existing DSP Lab journal before reading original RAM.
No operation mutates backing RAM, allocates heap memory or performs I/O.
Registers, the existing journal and optional emission output publish only on
success. The caller commits the outer transaction's ordered stores afterward.

`Addressing.actual` must be true. M0 and M2–M6 must be actual linear FFFFFF;
M1 is unused and accepts any 24-bit value. Default, unknown, circular participating
addressing and values outside 24 bits fail. The original oracle varies valid
unused M1 modes while requiring clean emulator diagnostics. Census/physical
require actual Y16 == 1; physical accepts an explicit Y2C in 0–12. The scan
bounds are 4096 words and 1024 searched rows. The inherited journal holds 8192
ordered stores. Exhausted scan, mapping or journal capacity fails atomically.
The bounded native contract is explicit; it does not model unknown DSP modes.

`bootstrap(read, writable, journal, allocateHigh, addressing)` implements 551CC.
It initializes the X:C00 binding stack, the actual cold flag 65536 and requests
128, 4000, 400, 80 and 200 words from actual 53B23. `allocateHigh(count, read,
writable, pending)` returns the actual nonzero allocation and must stage the
real manager changes into the same pending X journal. Retained bootstrap resets
ends/counts without allocating. Missing/zero allocation fails; the original
unchecked 53B23 exhaustion enters DEBUG rather than being a graceful miss.
X:53B03 is the canonical free start, X:53B04 the current end, X:53B05 the limit
and X:53B06 the shared free total, also consumed by actual P-code allocation.
Never reconstruct that shared total by summing data-bin sizes.

`preparePhysicalStorage(read, writable, journal, allocateGlobals, addressing)`
implements the 551AA prefix. It sets actual scratch base E00 and calls
`allocateGlobals(count, 0x1F4E, read, writable, pending)` for the real 53B71 linked
resource allocation. That callback owns the actual chain/header/manager/DMA
stores and returns the nonzero global base. This prefix has a native contract;
the complete 551AA allocation plus two-scan orchestration remains the caller's
explicit composition.

`emit(resources, read, writable, journal, bindingRegisters, relocate,
addressing, optionalEmission)` performs descriptor construction. `relocate(
descriptor, read, writable, pending)` must run the actual 089 loader when
requested and stage canonical manager/descriptor writes. The enclosing owner
must make X and P publication atomic together: a successful P journal cannot
be committed before later X compiler stages have also succeeded.

`Emission` holds at most 1024 nodes and 64 source invocations. A node records its
original descriptor/constructor, runtime-word address, first argument address,
constructor data-word count, source owner, runtime presence and stop state.
A source invocation records the actual selected model/wrapper, caller argument
cursor, emitted record/node span, parent and actual 57DC4 completion. This
metadata is transactional and introduces no new synthesized graph policy.
The rendering owner derives final buffer pointers from canonical compiled node
arguments, not the original caller's still-symbolic argument block.

`census(read, writable, journal, registers, actualY16, addressing)`,
`physical(read, writable, journal, registers, actualY16, actualY2C, addressing)`
and `initializeGlobals(read, writable, journal, addressing)` complete the
individual scans/publication. Global initialization also supports a zero count.
Canonical code/data banks and allocation/reset/retirement lifetimes remain
explicit. In particular, model 0's 56798 runtime copies actual primary Y:C00
audio, offset by Y27, into the compiled X output. X:C00 is a distinct compiler
stack bank; it must not be used to infer the source audio is zero.

## Verification and replay

Both O2 and undefined-behavior-sanitized builds passed against installed,
published DSP Lab 4c2807e9a1a039317093629e477d3c9ef69a6de6 with no local include
override. Each compares 292,683,592 memory/register values over 5376 scenarios
with zero differences. Cases include source models 0–7, all 32 constructor
policies, 2048 constructor argument/output aliases, conditional fixups,
scalar/vector reuse/liveness, global deduplication, cold/retained bootstrap,
640 actual high allocations, 1174 actual loader calls and 562 genuine 53B41
misses, including on-chip/external P/X aliases. Real MMU mapping is required;
fallback memory, DEBUG and invalid modulo diagnostics are rejected.

Native synthetic/private-resource tests also pass failure atomicity, missing
callbacks, guarded relocation, manifest publication, scalar/vector reuse and
512 allocation-free visits. The 085 binding producer's native regression
passes in the same build. Earlier cfa5e04 existing-API receipts remain historical
proof; the final delivered qualification uses published 4c2807e.

```sh
python research/check_descriptor_compiler.py \
  --firmware /path/to/Access\ Virus\ TI.bin \
  --original-source /path/to/gearmulator \
  --original-build /path/to/reference/build \
  --output /path/to/fresh/descriptor-compiler.json
```

Repeat with `--ubsan`. The scalar validation receipt records source, firmware,
resource, library and shared-header hashes. Private resources remain ignored.
Temporary seeds, binaries and generated resources use DSP Lab workspaces and
were removed. All 45 raw private disassemblies were replayed hash-exact and then
removed; their interval/hash inventory and replay recipe remain private.

Retained failed attempts include a hex-token lexical compile error, a runtime
variable shadowing error, rejecting the original class-0 no-op, swapping the
canonical free-start/end fields, invalid unchecked allocator exhaustion entering
DEBUG, an invalid unused-M1 fixture, and a sandbox MMU-fallback run. Each was
corrected and the final gate rerun; no diagnostic or equality gate was relaxed.

These are instruction/component and composition checks. Complete compiler
scheduling, wave-cache production, 551AA orchestration, linked allocation
retirement, source/quality/Unison scheduling, full-preset audio, normal MIDI
rendering and ARM/device performance require their own joined acceptance gates.
