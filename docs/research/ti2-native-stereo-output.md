# Native TI2 main stereo output

`canonical_stereo_output::Decoder` joins the master X ESAI output to the
second DSP's Y ESAI1 contribution for the main DAC pair. The caller supplies
one complete two-slot master packet and two complete three-slot slave
packets per audio sample. Master TX2 supplies left and right in the two
slots. The decoder finds the slave control marker, retains its wire phase
and reads the two slave lanes at their matching sample positions.

The prior block's final 36 words remain available across calls. A marker
found late in a block applies to the whole block, as in the original
formatter. After acquisition, a marker can shift alignment by a half
group while retaining the established lane. The decoder adds no slave
samples before acquisition. Signed24 words convert directly to float
before addition; there is no clipping, gain fitting or resampling.

Processing uses bounded storage and performs no allocations. A partial
packet, invalid word or insufficient output capacity leaves the decoder
and destination unchanged. Reset returns both the alignment and the
preceding group to startup state.

## Original formatter comparison

The reference calls the unchanged local OsTIrus `dspMultiTI.cpp` formatter
and original interleaved ESAI output method directly. The checker feeds
identical synthetic signed24 packets into the native decoder and original
ESAI output queues. The optimized and ASan/UBSan runs each match **30,888
float words bit for bit** across 288 blocks and all 36 alignment phases.
They include 30,744 nonzero slave contributions, 7,703 overrange summed
words, 288 rejected-input/capacity controls, and 36 resets. Marker
acquisition, a late marker, a wrong-lane marker, a half-group shift and
one-sample block boundaries are exercised. The first builds exposed a
test-only non-constexpr conversion and an unnecessary CPU guard. The
final receipts preserve the commands, original source and archive hashes,
and verified scratch cleanup.

```sh
python research/check_canonical_stereo_output.py \
  --original-source /path/to/local/gearmulator \
  --original-build /path/to/verified/interpreter-build \
  --output /path/to/fresh/stereo-output.json
```

Add `--sanitize` for combined ASan and UBSan. This test uses no firmware or
original musical material. Source and packet provenance for the standalone
test do not establish continuous playback. The native board still needs
to generate and transfer the actual master and slave packet streams in
their original order, including the bidirectional control link. The
desktop and MPC wrappers do not yet consume this decoder. Only the main
DAC pair is covered by the comparison.

## Peer link and queued output

`canonical_esai_peer_link::Transport` stages the dual-role Y connector and
holds complete master X and slave Y frames for the existing stereo decoder.
Each transmitted Y frame offers slot 1, lanes 0 and 1, to the opposite role.
The next ready Y receive inserts these two words into slot 0 and pads a short
caller-supplied ADC frame to three slots. The original sends zero control
words for its short TX frame. Cold setup has 512 queued control pairs from
master to slave and an empty queue in the reverse direction. Both directions
use DSP Lab's fixed FIFO.

`prepareYReceive` reads and prepares a peer word pair without consuming it.
The input is consumed only when the actual port publishes
`receiveFrameConsumed`. Each prepared input is bound to the role, receive
ordinal and cold generation. Invalid or stale input and full output preserve
all queues. A primary block requires one complete two-slot master X frame
and two complete three-slot slave Y frames per sample. The caller supplies
disjoint output and scratch buffers sized for the intended formatter block.
The decoder sees the complete block before publishing any samples so marker
acquisition and prior-group retention follow the original call boundaries.

Add `--peer-link` to the original comparison command. It constructs both
original DSPs and calls their unchanged ESAI connection and formatter
callbacks with a declared slot interleave and generated, nonmusical TX/ADC
words. O2 and ASan/UBSan passed with two genuine MMU mappings and zero
emulator faults. Each run matches 29,472 transmitted words across 1,755
physical frames, 16,848 receive words, and 702 float PCM words over 23
formatter blocks. The 350 samples with an additive contribution confirm
slave audio reaches the result. The 69 rejection controls include empty
input, inadequate output capacity, simultaneous TX with a full primary
queue, and repeated or reset-invalidated receive tokens. The native bridge
and decoder performed zero allocations. The decoder-only 36-phase regression
also still passes.

The board caller owns both roles' actual deadlines, pending IRQs, ADC
availability and device slot clocks. OsTIrus uses model cycles, runs its
serial clock at three times the sample rate, and uses Y divider 0 and X
divider 2. It publishes Y transmit data before a potentially waiting Y
receive callback. The transport accepts complete tick effects directly or
through `serviceAudio`, which joins the actual native clock, ESAI, DAX and IRQ
state with the receive token and output queues. A rejected prelude or
publication preserves the incoming board state and transport queues. A
continuous board owner must prove peer readiness at that window
or preserve the in-progress TX/RX boundary when a receive waits. The
original overflow/drop and host wait policies are outside this no-overflow
fixture. Qualification of active firmware-driven slave Y audio lanes,
ESAI DMA listeners, and the first delivered host frame remains separate.

The `--clocked-peer` fixture supplies a declared six-tick sample cadence and
starts the slave three ticks ahead to exercise the first master receive.
The two native boards run their retained clocks. The original port and
formatter calls consume the same test words on the declared slot schedule.
Both O2 and ASan/UBSan match 2,622 transmit words, 1,500 receive words and
62 stereo float words across five output blocks. Thirty samples carry a
nonzero slave contribution. The first master receive, attempted before the
slave sends a frame, checks clock, port and queue rollback. Native processing
allocates zero times. The initial sandbox run matched the numerical checks
but failed original shared-memory mapping. Both final runs use two genuine
MMU mappings and remove their temporary workspaces.

## Live original output census

The local probe starts a new stock JIT device for each case, notifies the
firmware of the sample rate, and observes the existing TX callbacks. It
records scalar counts, port registers and first/last model-cycle counters.
The probe leaves the downstream consumers in place and creates no audio
file. `check_reference_log` requires two genuine MMU mappings and zero
faults for every admitted case.

```sh
python research/check_canonical_esai_live.py \
  --original-source /path/to/local/gearmulator \
  --original-build /path/to/local/jit-build \
  --firmware /path/to/local/ti2-firmware \
  --rates 48000 --scenarios idle single multi-held \
  --output private/live-esai-fresh.json
```

Ten baseline cases passed across 44.1 and 48 kHz, covering boot, idle,
Single notes, Multi loading and held Multi notes. At 48 kHz the master X
output had 7,951 nonzero TX2 words in each of its two slots over 8,192
observed held frames. The slave peer link also had 7,711 nonzero TX0 words
in slot 0 of held Multi frames. The held Multi used the original host
play-mode message and the built-in arrangement.

At 48 kHz the live X TCR/TCCR were `007D1C`/`040200` on both DSPs, with
all slots enabled. The model was running at 133.12 MHz and scheduled a
462-cycle base serial tick. Three base ticks per X slot and two slots per
frame give 2,772 model cycles per X frame. The measured master X frame
callback averaged 2,771.89 model cycles at idle and 2,771.47 during the
held observation. Callback spacing varies with the original scheduling.
The configured X transmit exception and last-slot vectors target P52019
and P52012. The X transmit interrupt enables were clear at the reported
first and last boundaries. The Y last-slot vector targets P0D1F on the
master and P0D3F on the slave, the entries covered by the existing native
interrupt body.

The observed slave Y TCR was `D17903`, enabling TX0 and TX1. Slave Y
TX4/TX5 remained zero. Request-based ESAI TX DMA was absent from the
sampled frame boundaries on both ports. The original echoed global USB
configurations 0, 1 and 2 in nine additional 48 kHz cases; the observed
TX enable mask and held-frame lane pattern stayed the same. Sending
per-part analog-output commands yielded no per-part firmware echoes, so
that intervention does not verify a distinct active slave analog route.
Its 44.1 kHz attempt produced original memory faults and was excluded.

The `--trace-writers` pass observes register writes through temporary copies
of the original ESAI and DMA methods. Idle, Single and held Multi at 48 kHz
all passed the reference gates. Each held window contained 16,383 writes
to each of X TX2, TX3 and TX4 on each DSP. Every master write reported
the original JIT block for P0D1F, and every slave write reported P0D3F.
Exactly 15,902 master TX2 writes in each held case were nonzero, matching
the 7,951 nonzero emitted words per slot. Slave Y TX0 had 7,711 nonzero
writes in the held Multi case. Slave Y TX4/TX5 received zero writes of
any value. No observed TX writes occurred inside a synchronous DMA write.
The JIT PC for the Y TX0/TX1 register calls reflects varying interrupted
blocks and does not identify their fast-vector instruction address.

The private receipts for these checks are `live-esai-old-jit-staged-mmu-01.json`,
`live-esai-port-geometry-mmu-02.json` and `live-esai-usb-*-geometry-mmu-01.json`.
The writer receipt is `live-esai-writers-mmu-02.json`. An earlier diagnostic
exhausted its per-address observation table when the Y writes reported
varying interrupted PCs. The final observer counts native handler ranges,
unresolved CPU PCs and all DMA channels separately without a trace limit
inside each frame window.
In-sandbox controls failed the two-MMU gate because both POSIX shared
memory mappings were denied. A separate fresh-build Multi attempt also
produced emulator faults. The successful observations used the known
stock JIT archive set with local shared memory enabled. All scratch builds
and temporary outputs from these checks were removed.
