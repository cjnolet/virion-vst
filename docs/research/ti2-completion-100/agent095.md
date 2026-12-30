# Investigator095: canonical cold allocation and resource ownership

The canonical startup owner consumes authenticated ordered loader stores from the
local TI2 firmware. The extractor includes the actual71-word bootstrap and its
P80000 relocation, then preserves command-store ordering and external aliases.
It supplies no captured live-node image. Firmware/resources remain private.

`canonical_startup::Owner` owns one canonical physical bank image. Resource
`HeapWords` borrows its initialized heap directly, with explicit copy/move
rebinding. `canonical_memory::Owner::initializedSpan` rejects unknown words,
invalid/empty/overflowing ranges and low/external boundary crossings. Its mutable
borrow is for qualified resource stores, with no concurrent reset/resize/move;
a copied aggregate must rebind its own borrow before exposure.

`freshOsTirusAllocation()` is an explicit reference-construction operation. The
original MMU backing is freshly zeroed, and its self-test leaves X1FFFF=111111,
Y1FFFF=222222,P1FFFF=333333 and shared20000..20002=444444,555555,666666.
A complete qualified-aperture comparison verifies those exact facts before any
loader writes. The strict bank owner's ordinary `prepare` still leaves
unspecified words absent. Firmware reload overlays existing allocation; it does
not repeat fresh construction or erase retained state.

OsTIrus also maps an independent1M-word invalid-address backing page, repeated
above its physical1M aperture and shared by P/X/Y. The startup owner identifies
this separately through `readDsp`, retains its writes across reload/copies, and
rejects peripheral addresses. It never aliases this backing onto physicalF0000
or supplies it for a missing physical word. Its zero initialization models fresh
OsTIrus construction, not an assertion about unconnected hardware bus reads.

Concrete routines include P53C3B/P198/P19B heap fill and queue stores, P5C422
aligned linked allocation, complete P53871 RAM/resource dispatch, P57D5E code
bootstrap, P551CC compiler storage allocation, ten earlier control/part leaves,
P52F46's55-voice prototype replication and P56287's16queued part descriptors.
The latter composes actual5432C/5423A/542AA/561EC/54342 behavior: resource chains,
parameter stores, E2 pattern copies,2D2 expanded parts, linked descriptors,
physical part maps and exact per-instance reset stores. The descriptor state is
8(queued); these stores do not assert normal MIDI renderer admission.

The synchronous `ti2_linked_allocation.hpp` and `ti2_canonical_resources.hpp`
interfaces let a note/receiver transaction compose actual53B71 allocation and
53BEB retirement. `forwardManager` forwards prior journal manager stores while
preserving the borrowed heap and real DMA event identity. Retirement actually
services completed queue nodes, merges free bins, poisons headers, clears and
appends the incoming chain, and returns real DMA arm/fill effects in the same
pending plan. No completion interrupt is manufactured.

## Qualification

O2 and UBSan each pass25,952,085 startup word checks, native span/lifetime/error
contracts and allocation-free compiler/heap/publication visits. O2 and UBSan each
pass75,497,280 resource-chain checks across32fresh original MMU contexts. The
separate linked allocator passes512original contexts and4096exact checks.
All successful original runs require genuine MMU, empty stderr and clean emulator
diagnostics; owned DSP Lab workspaces are removed after each run.

The16part qualification explicitly supplies the documented original DO-entry
LA/LC and return-PC stack, executes the original56287prefix, each real562B6..562FA
instruction body, and its epilogue. It is a bounded original loop-context oracle.
The interpreter's recursive DO transport cannot survive52044 temporarily popping
SSH below the outer loop. Unmodified whole-entry JIT trials instead reached a
NULL generated-code target. Those failures remain invalid references; neither
is counted as a whole-entry pass. Resource dispatch uses original interpreter
execution except the genuine-JIT5C422invalid-chain accesses.

## Remaining joined work

Root owns closure of the real47B51/47F53default callback tables and joins them
between the two52F46prototype visits. Their exact authenticated callback/value
catalog is retained privately. These callback stages, actual subsequent queued
program/compiler service, note/quality admission, and the normal renderer remain
separate from the qualified allocation/descriptor mechanisms here. The full
unmodified entry/JIT failure is also distinct from native correctness.
