# Investigator089 — program code relocation and bootstrap

Implemented `ti2_program_code_relocation.hpp`, its original-instruction checker
and maintained runner, plus native transaction/alias tests. This is an actual
compiler/resource producer; normal voice rendering and event scheduling remain
separate integrations.

`allocate` reproduces P53B41 using the actual supplied free-table cursor and
end. It scans retained rows, allocates from the first sufficient row, preserves
empty rows and subtracts the same canonical X53B06 total. This entry has no
P53B38 doubled-total test and does not create P53B71 payload headers. The low
program-cache table is distinct from the external data-heap directory, so its
canonical callback access must cover actual compiler globals and on-chip RAM.

`relocate` implements P57D81. It requests descriptor.X3 plus one words through
that actual allocator, writes the original DEBUG word at the returned P base,
updates descriptor.X0 to base+1 and copies the requested words from its actual
original X entry into P memory. The copy includes the original boundary overlap:
its last word occupies the next allocation's DEBUG slot. This behavior is
preserved rather than adjusted. No relocation fixup, reference count or free
occurs in this routine. A genuine allocation miss returns successfully with
the original high entry retained. Missing memory or a producer failure is a
separate status, with no substitute loaded entry.

`bootstrap` reproduces P57D5E/P57D72. It retains the nonzero Y57D08 fast path,
initializes the actual 124C/9B4 code-pool row, scans the authentic descriptor
catalog and loads eligible entries. Its short MOVE immediate stores 10000 in
the flag. Actual Y/X shared mapping is explicit; an unknown layout is rejected.
Relocation uses the original linear M0/M5/M6 convention; the bootstrap
catalog walk additionally requires linear M4. Other modifier modes are outside this API's admitted
calling context.

The API composes DSP Lab's fixed write journal with the existing TI stored-word
and accumulator transfer policies. A compiler shares its preceding canonical
X journal. On-chip P stores use a separate pending journal; actual external
P/X aliases enter the same X journal, retaining interleaved order and forwarding
before later reads. Publishing X followed by disjoint on-chip P cannot overwrite
a later aliased X store. `publishPrograms` clears its pending state after
publication. Callers clone both X and pending P state for the complete outer
constructor/liveness transaction, and publish only after that transaction
succeeds. Staging performs no allocation, I/O or audio buffering. Resources,
backing lifetimes and real completion scheduling remain caller-owned.

Optimized and O1/UBSan runs each pass **103,769,600 exact memory/register
comparisons**: 2,048 loader contexts (1,861 successful allocations and 187 real
misses), 128 authentic-bootstrap scenarios and 8,064 catalog calls. The original
interpreter uses genuine MMU mappings with no faults or stderr. Tests cover
on-chip and external P storage, source/output and free-table aliases, all
modified words, retained guard behavior, allocator-total underflow and register
outputs. Native synthetic and authenticated private-resource modes additionally
check rollback, independent copies, prefix forwarding, capacity failure,
original boundary overlap and 256 allocation-tracked visits with zero
processing allocations.

Investigator088's separate full source compiler join uses this frozen header:
its optimized gate passes 292,495,312 exact checks across 5,184 scenarios,
including 64 actual-loader source0–7 compiles, 1,174 loader calls and 562 genuine
misses. Its final combined qualification is reported by investigator088.

Two early fixture failures are retained privately. The first used the
interpreter's TReg24 accessor for the eight-bit B2 register; it now reads full
raw56 B through the correct API. The second compared untouched synthetic banks
from a previous original run with a stale native fixture before bootstrap;
both fixtures now initialize the same physical banks. DSP logic did not change
for either correction. Raw disassembly and disposable binaries/seeds are
removed after retaining recipes, source hashes, scalar findings and failures.
Firmware, program payloads and captures remain private and ignored.

Reproduce using the pinned installed DSP Lab interpreter:

```
python research/check_program_code_relocation.py \
  --firmware /private/Access\ Virus\ TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/reference-build \
  --output /private/fresh-relocation.json
```

Add `--ubsan` for the sanitizer cohort. The runner authenticates the firmware,
uses DSP Lab-owned disposable workspaces and rejects invalid original MMU or
fault diagnostics. No device installation, hardware performance, listening or
complete preset-renderer claim is made.
