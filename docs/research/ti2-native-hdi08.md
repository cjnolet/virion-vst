# Native TI2 HDI08 host port

The DSP56362 X host port owns HCR, HSR, HPCR, HDDR and HDR, along with the
HORX receive and HOTX transmit registers. The owner uses the stock TI2
OsTIrus transmit policy and the 200-instruction receive interval.
Both FIFOs hold 8,192 words. The host producer receives backpressure at
capacity and can resume with unchanged queue contents. Host ingress masks
incoming words to 24 bits.

An HSR read computes receive-data-full and consumes one deferred HF0/HF1
latch. A DSP write to HSR leaves those flags and the transmit state
intact. The TI host's immediate flag path waits for earlier RX words to
drain before changing the flags. A deferred pulse occupies the latch
until HSR reads it, so successive edges can be delivered individually.
A HORX bit test peeks. A destructive read pops one word and releases the
outstanding RX service latch. Reading an empty HORX returns zero and
also releases that latch. Clearing the queue alone preserves the latch.

With the port enabled, an eligible RX request takes priority over TX.
Its deadline uses retired DSP instructions. At the due visit the port
produces vector 0x60 and requests another visit at that boundary. HOTX
writes and TX-interrupt enable edges accumulate transmit requests. An
eligible TX visit consumes one request, sets transmit-data-empty and
produces vector 0x62, independent of when the host drains the FIFO.

Register and queue accesses return their host notifications and any
earlier wake request. The board applies that wake to its shared minimum
deadline. After its peripheral prelude, the board submits returned
vectors to the existing IRQ arbiter. The IRQ arbiter coalesces an already
pending masked source and retains the order of distinct requests.
The port requires a complete DMA snapshot when its decision depends on
a listener and rejects a due unowned HDI DMA transfer before changing
the queues, latches, or interrupt state.

The genuine original-interpreter comparison uses the actual HDI08 and
DSP56362 peripheral implementations. It controls the retired instruction
counter with a NOP fixture and uses two short IRQ vector witnesses to
identify real CPU admissions. The probe checks register results, FIFO
order and overflow, callbacks, the shared wake target and paced vectors.
It covers peripheral reset with live queues and deferred flags, and
checks blocked conditions for unowned DMA and unavailable data. Run
`research/check_canonical_global_frame.py --force-interpreter --hdi08`
with the matching original source/build, local authenticated firmware
and a fresh private output path. Add `--ubsan` for the sanitized build.

The optimized and UBSan comparisons each matched 229,997 values. They
observed seven wake changes and seven actually delivered IRQs, including
both unmasked requests in the repeated TX control. The private receipts
`private/canonical-hdi08-stock-o2-02.json` and
`private/canonical-hdi08-stock-ubsan-02.json` record genuine MMU mapping,
stable source and reference hashes, zero faults and verified workspace
removal.

This comparison ends at queue and IRQ admission. Firmware vector bodies,
host commands, OS ring forwarding and board scheduling have their own
owners.
