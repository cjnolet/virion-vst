# Native load governor

`ti2_canonical_load_governor.hpp` implements P548EA with the complete canonical
register state and ordered physical-memory journal. It uses the existing native
ring meter, raw56 interpolation, quality/profile loaders and work retirement
processors. It preserves fractional slew accumulators, the conditional flags
needed across parallel moves, the actual busy-loop count, and the first
high-pressure accumulator before a successful steal reloads stored history.
It neither substitutes a successful retirement nor supplies default table words.

The caller owns physical memory, program/work chains and R7. The processor
allocates nothing and publishes no memory itself. Missing words, invalid
addresses/inputs, unsupported operations, journal exhaustion and the explicit
steal budget return errors with registers, journal and frontier unchanged.
Pending writes are forwarded to nested processors, including aliased lookup
cells. Reset means supplying the actual initial register/memory history.

The API is `process(Entry, Registers&, const Read&, Writes&, Frontier&,
unsigned maximumSteals = 1024) noexcept`. `Entry::service548EA` runs the ordinary
CPU body through return. `prefix548EA` stops before P54902; publish its journal
before admitting actual external events. `resume54902` consumes the resulting
physical memory and actual R7 supplied by that executing owner. `Frontier`
reports the next entry, busy-loop NOP count, steal calls, profile loads and
work-quality requests. `delayNops` is not a complete instruction or cycle cost.
Neither a successful call nor an empty event queue advances peripheral time.

The native frame-utility dispatcher binds P548EA directly, and
`Engine::processTI2CanonicalLoadGovernor` exposes the same processor. These
canonical interfaces do not activate ordinary `Engine::render` playback.
Complete SR/SSH/LA return state, arbitrary interrupt interleavings, physical
retirement with large DMA releases and complete main-loop timing are outside
this processor's qualification.

The maintained checker is `research/check_canonical_load_governor.py`; it
requires the provenance-verified original interpreter build and the local
firmware identified in the scalar receipt. Native and original retain their
own physical RAM between visits; original results never repair native memory.
The cohort contains full calls, independent prefixes/resumes, sequential
prefix/publication/explicit matched R7 observation/resume, real selected steals
and immediate nonphysical retirements with explicitly empty allocation queues.
Eight exact signed24 RNG coordinates exercise each API history, including zero.
Every visit compares all canonical data/R/N/M/raw56 registers and physical
P/X/Y RAM, actual delay count, and original stack/loop/interrupt boundaries.
The public frame dispatcher is compared with direct processing too.

The native contract additionally exercises late missing lookup rollback,
pending aliases and measurement forwarding, capacity and zero-steal-budget
rollback, invalid inputs, explicit publication, Engine/dispatcher journal and
register equality, and zero processing allocations. Sanitizer and optimized
results belong to the [scalar receipt](../validation/ti2-native-load-governor.json).
These are CPU-contract checks, not full-preset audio or hardware qualification.

Retained failed attempts include an invalid original prefix stop, an unrelated
inherited write-count assertion, and an initial delay observer that missed the
interpreter's recursively executed DO loop. The corrected observer measures the
original instruction-counter delta across the DO operation minus that DO
instruction. Actual LA/LC restoration is checked. Arithmetic comparisons remain
exact; no tolerance or output fitting was introduced. Private receipts retain
these failures and promotion deltas; completed disposable workspaces are removed.

Hard4, Tape Delay and complete ordinary canonical startup/scheduling remain
open. This governor supplies one required shared runtime owner; it does not
complete the engine-wide fallback-removal request.

The subsequent [current-main integration](../validation/ti2-native-runtime-owner-current-main.json)
preserves the newer native oscillator admission and UI changes. The governor's
optimized original comparison and full native/actual SDK checks pass on those
merged sources too. Historical sanitizer/source receipts remain separate.
