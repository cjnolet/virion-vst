# Native TI2 HDI interrupt bodies

The authenticated loader's untouched RX vector `P:60` calls `P:5237D`, and
TX vector `P:62` calls `P:523A1`. `canonical_hdi_interrupt` executes those
fixed native bodies with the stock `canonical_hdi08::Port`. It hands an incoming
word to the appropriate firmware RAM ring or sends a word already in the TX
ring. Packet interpretation remains with the existing host-packet owner.

| Path | Instruction count | Original model cycles | I/O at instruction offset |
| --- | ---: | ---: | --- |
| RX bit 7 set, X25 and modulo 128 | 15 | 27 | HORX peek +1, pop +10 |
| RX bit 7 clear, X27 and modulo 512 | 15 | 29 | HORX peek +1, pop +10 |
| TX X2A differs from X29, modulo 640 | 32 | 53 | HOTX write +20 |
| TX X2A equals X29 | 31 | 51 | HCR HTIE clear +20 |

The RX handler restores R0/M0 and updates only the selected RAM cursor. An
already-queued RX whose input is cleared takes the verified long-ring branch
and writes the original empty-read zero. The TX handler restores its
accumulator and scratch registers. An empty ring clears HTIE and leaves the
TX cursor in place. The shared address helper supplies the original modulo
wrap at each update.

The caller authenticates the fixed code, safe stack, ordinary unprevented
admission and stable host behavior through RTI. `dispatch` also requires
complete IRQ request history through the return. It admits the FIFO head,
checks the actual vector words, commits the selected body and returns the
actual caller PC/SR, instruction and model-cycle counts, and RTI inhibition.
Writes, HDI state and queue changes commit together. Capacity, budget, invalid
code, missing data and timing failures leave those owners intact.

`dispatchOpaque` shares that transaction for a retained caller that owns its
continuation and saved status. It accepts the observed interrupt mask and a
zero arithmetic-mode projection. The fixed long-interrupt JSR and RTI
preserve the interrupted PC and status, so this interface carries only their
preservation facts. It requires the same safe-stack, known-code, stable-host
and complete-IRQ-history conditions as the numerical interface.

The result carries each HDI access in order with its original absolute wake
epoch and passive notification flags. A composing board applies the earliest
wake to its existing deadline and publishes those effects once after success.
The separate HDI host command vector, nonstock TX latch mode, unowned DMA
listeners and arbitrary asynchronous host effects during the body remain
outside the admitted scope. This component requires a board caller to connect
it to ordinary playback.

## Verification

The reference fixture lets the stock original peripheral generate each IRQ
while the CPU runs its real prelude. The next CPU boundary takes the untouched
vector and executes its original body through RTI. Twenty fresh genuine MMU
fixtures cover the four paths, both RX and TX wrap edges, and the cleared RX
control. The fixture compares the full P/X/Y return image, modeled registers,
caller stack/loop state and PC/SR, FIFO words, passive callbacks, early wake
and precise counters. All 20 requests, 20 earliest wakes and 16 callback epochs
match, with 20,972,772 exact comparisons and zero emulator faults per run of
the initial numerical-dispatch cohort.

The opaque qualification retains those 20 unchanged original cases and pairs
each with an original case that complements all eight caller CCR bits and
changes the real interrupted continuation by one instruction. RAM, modeled
registers, host queue, mask and peripheral schedule are identical within each
pair. Both native entry points must match the original, and the original RTI
must independently restore its captured PC and status. The opaque and
numerical paths must agree on all ordered writes, accesses, FIFO words, port
state, wake epochs, counters and IRQ return. These rows also agree between
the two original CCR controls after accounting for each restored caller.
Each build passes 40 genuine MMU cases, 40 earliest wakes, 32 passive callback
epochs and 41,951,952 exact comparisons with zero emulator faults. The private
receipts `hdi-interrupt-opaque-o2.json` and `hdi-interrupt-opaque-ubsan-asan.json`
retain source bindings and verified workspace removal.

The optimized and UBSan reference builds used the same authenticated local
firmware, source-verified debugger-off `FORCE_INTERPRETER` archives and the
installed DSP Lab pin `a5805e7b7645f9d62a6ecd4030991bab52bf9edf`. Native O2
and ASan/UBSan tests cover rejection after RX access, budget and counter
rollback, stack/code guards, exact wake and allocation-free execution.

The first fixture queried the original core's combined interrupt/processing
predicate at RTI. It remains true during RTI inhibition even with both queues
empty. The final fixture checks the pending queues and inhibition
independently. The first failure is retained with the successful receipts.

Reproduce with the pinned DSP Lab environment and a fresh private receipt.

```sh
python research/check_canonical_global_frame.py --force-interpreter --hdi-interrupt \
  --firmware /path/to/local/TI.bin \
  --original-source /path/to/local/gearmulator \
  --original-build /path/to/verified/interpreter-build \
  --output private/hdi-interrupt-stock-o2.json
```

Add `--ubsan --asan` for the sanitized run. The ordinary maintained gate is
`build/ti2_canonical_hdi_interrupt-test` in `make ti2-completion-test`.
