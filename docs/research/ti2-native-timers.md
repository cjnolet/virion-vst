# Native TI2 timer deadline service

`canonical_timers::Owner` retains the three X-port timer blocks at
`X:FFFF84..FFFF8F`. The supported active mode is internally clocked,
unprescaled, restarting PWM. The fixture executes original startup entry
`P:4F34D` for both DSP roles. This entry loads `0xFFDFF8` and enables Timer 0
in both roles. The master also enables Timers 1 and 2. Setup supplies the
actual original service interval. The reference default is 2,048 retired
instructions, and the differential also checks an explicit interval of two.

`prepareCold` initializes the owner at board construction. A continuing board
can retain the owner or restore its observed `Snapshot`, including the last
timer update and reported deadline. `write` takes the raw register value and
the current retired-instruction counter. It preserves the read-only DI pin
and applies compare/overflow flag clearing. A write leaves the timer clock and
scheduled deadline where they were. The selected-LFO TCSR journal contains an
already-transformed readback and must stay out of this raw write endpoint.

`service` takes the board's retired-instruction counter. It retains an odd
instruction for the next clock update and preserves the zero count between PWM
overflow and reload. It returns the original instruction delay, including zero
at an overdue boundary. A service requests at most one overflow and one compare
per timer, in timer order and with overflow first within a timer. Overflow sets
its flag when its IRQ is disabled. Compare always sets its flag.

| Timer | Compare vector | Overflow vector |
| --- | --- | --- |
| 0 | `P:54` | `P:56` |
| 1 | `P:58` | `P:5A` |
| 2 | `P:5C` | `P:5E` |

The owner uses bounded storage. Unsupported modes, invalid or regressing
counters, arithmetic overflow, and insufficient request capacity preserve the
incoming state. Pin-driven, prescaled, and measurement modes are outside the
active scope.

The original board runs ESAI, DAX, HDI, timers, DMA, then the external callback,
taking the minimum returned instruction delay. The timer owner supplies its
stage's delay and ordered requests. The board still owns stage gating, IRQ
admission and vector bodies. The startup check covers the timer setup entry
alone. The differential's temporary vector bodies record FIFO order and return
with RTI. Full cold startup and the original active IRQ bodies require separate
qualification.

## Qualification

The optimized and UBSan harnesses used the authenticated local TI2 firmware,
source-matched debugger-off `FORCE_INTERPRETER` archives and DSP Lab pin
`a5805e7b7645f9d62a6ecd4030991bab52bf9edf`. Each passed 7,618 exact checks on
16 independent fixtures with genuine MMU mappings and zero emulator faults.
Per run, the comparison covered 224 explicit MMIO writes, 224 polls, 152 timer
updates, 200 delivered requests across all six vectors, and 51 polls with
multiple requests. The separate native test passed resume, rejected-write and
capacity atomicity, and zero-allocation checks.

The initial PC-sampling fixture missed short IRQ handlers executed within one
interpreter call. The retained FIFO recording checks their actual execution
order. An intermediate native fixture expected the write value's DI bit to
read back despite the original pin being low. The final fixture corrects that
expectation while exercising the same raw writes. Both failures remain in the
local evidence.

Run from the repository root with the exact DSP Lab pin installed. Use a fresh
receipt path for each run and add `--ubsan` for the second build.

```sh
python research/check_canonical_timers.py \
  --firmware /path/to/local/TI.bin \
  --original-source /path/to/local/gearmulator \
  --original-build /path/to/verified/interpreter-build \
  --output private/timers-final-o2.json
```

The private optimized and UBSan receipts retain the exact source, firmware,
closure and binary hashes. Both DSP Lab workspaces, including the seed and
executables, were removed and independently checked absent.
