# Native TI2 source-frame boundaries

`canonical_source_clock_frame::prepare` composes P53840 through the actual
P5384B call site. It advances the shared oscillator and effects random pair
once via P53105. Y4A and Y4B enter the same provisional RAM journal as the
following timing and MIDI services. The next call is P5630A. The caller owns
its return frame and the publication of the journal.

The original comparison stops before the P5384B JSR. Stopping at the P5630A
entry instead adds one real hardware stack frame. Two earlier attempts failed
the expected pre-call stack check for that reason. A subsequent sandboxed run
could not open shared memory for MMU mapping. The successful runs used genuine
MMU mapping.

The [MIDI-aware source-frame integration](ti2-native-source-midi-frame.md)
adds explicit native retained-queue ownership to this prefix and an Engine
endpoint through the pre-serial global frame. Its queue State carries actual
C2 alongside the registers; active note and controller cohorts remain separate
from the idle-queue global-frame cohort below.

`canonical_post_serial_frame::prepare` accepts a completed original P5206D
native serial session. It consumes that session's registers and ordered CPU
journal, then runs P5CE77, the actual return at P54BA5, smoothing P55A4D, the
P548EA load governor and P54149's P54AE2 graph-growth call. The bridge returns
the real DE0 voice-supervisor entry. Incomplete serial work, the wrong serial
entry or an unresolved fast instruction rejects without modifying output. The
caller owns the P56341/P5384D return stack and the serial peripheral state.

The standalone clock and post-serial comparisons use 96 supplied RAM contexts
with three consecutive visits each. They check all represented registers and
physical memory, including the original stack and loop boundaries. The
post-serial comparison executes both actual JSRs and both returns. It supplies
the canonical pre-serial context at P5633F, so the separately qualified P5630A
body is outside that comparison.

| Native boundary | Visits | Exact register/RAM/I-O checks | Largest local journal contribution |
| --- | ---: | ---: | ---: |
| P53840 to P5384B | 288 | 301,998,816 | 51 |
| P53840 to P5633F | 396 | 415,247,580 | 6,961 |
| P5384D to P0DE0 | 288 | 302,007,168 | 63 |
| P5385B to P5385F | 288 | 302,007,168 | 6,781 |

All 288 clock visits advance the phase pair. The comparison observes 32 MIDI
receive and 48 MIDI transmit visits. The post-serial comparison includes 96
serial count stores, 144 actual smoothing stores, 149 graph-growth stores
and 120 governor delay visits. The original interpreter returns no faults.
Optimized and ASan/UBSan checks agree. Native unit tests check journal order,
retention, missing/unknown inputs, atomic rejection and zero allocations.

Run `research/check_canonical_global_frame.py` with `--source-clock-prefix`,
`--joined-clock`, `--post-serial-bridge` or `--post-cache-bridge`, a fresh output
receipt, the authenticated local firmware, and the provenance-verified
interpreter archives. Add `--ubsan --asan` for the sanitized gate. DSP Lab
removes the compiled checkers and loaded seed image.

The serial cohort exercises the original MIDI and countdown returns. Full
serial recalibration and its 8192-word clear require their own publication and
capacity check when joining this bridge to the global frame. Hardware time,
live IRQ scheduling, the DE0 supervisor and desktop or MPC playback remain
outside the scope of these results.

## Joined clock and global controls

`canonical_pre_serial_frame::prepare` feeds the clock journal directly into
P5630A and runs until its pre-serial P5633F boundary. The transaction augments
the supplied caller stack with the original P5384D return from the P5384B JSR.
The serial owner receives that caller stack before the original P5633F JSR
would push its own P56341 return. If either native preparation rejects, the
original input registers, caller journal and dependency policies remain intact.

The opt-in original comparison uses a fixed subset of the existing global
frame fixtures. It independently reads the shared phase pair at the return
from P53105, then checks physical RAM, the supported peripherals, the complete
represented registers and both actual SSH words at P5633F. Across 132 scenes
with three retained visits each, all 396 original phase pairs match in both
optimized and ASan/UBSan checks. There are
44 MIDI receive visits, 82 transmit visits, 2,044 control callbacks, 99 selected
program visits, 99 arpeggiator visits, 33 pending releases, 3,168 reset messages,
and 86 visits with input-buffer writes. The first combined fixture inherited
random audio at the transport cue and faulted when the clock prefix interpreted
it as an event pointer. Follow-up fixtures put the idle cue at its actual
scene-specific ring offset. The standalone global-frame recipe continues to use
the original fixture allocation and entry point. Both recipes build original
and native test programs from a frozen source copy.

## Retained work after cache return

`canonical_post_cache_frame::prepare` consumes the staged P5FBAB cache owner's
completed cursor after the caller publishes its last plan. P5385B invokes the
existing P5CC42 buffer selector and transfers. P5385D jumps to the native P545FE
retained-program and extra-work scheduler. Both share the post-cache CPU
journal and original caller SSH/LA. A rejected retained visit rolls back the
preceding buffer changes. Successful completion hands P5385F to the output
preparation owner. A queued DMA keeps its original resource owner.

The independent comparison executes the actual P53859 JSR. Last jumps to the
shared original P101 return include 96 budget returns, 160 idle returns, and
32 empty pending scans. The bridge then matches 48 original buffer swaps,
157 retained-program visits, and 82 extra-work visits. The cache prefixes in
this cohort issue no DMA. Optimized and ASan/UBSan checks agree. Earlier
resource and cache tests qualify further eventful prefixes separately. The
ordinary VST3/MPC render path remains outside this comparison.

## Physical ESAI output during the wait

`canonical_wait_esai::Poll` continues the actual P5525D call through P5200A.
It uses the retained serial CPU session, the concrete ESAI/DAX prelude, and
the native vector dispatcher on a single set of peripheral owners. The
caller supplies the real instruction and model-cycle counters, P5525F
return stack, board deadline decision, and request completeness. A long
interrupt returns to the interrupted polling instruction. A fast pair
retires that instruction within its own prelude. Successful steps retain
the serial clock, TX/RX words and queued interrupt order. The CPU journal
remains provisional until the actual RTS. Published frames belong to the
caller and must be consumed once.

The original-interpreter check uses four separate MMU-mapped fixtures. It
compares the original instruction deadlines and both CPU counters at each
boundary, along with the register file, P5525F stack, TFS/status, R7/X17,
pending vectors and every slot/lane sent to the serial callback. An
unavailable TX sink causes no committed clock, slot, IRQ or RAM changes and
the same prelude succeeds once capacity is restored.

Both optimized and ASan/UBSan checks passed 89,628 comparisons at zero
error. They include 955 ordinary steps, five long returns, four fast
pairs, 13 peripheral preludes, seven serial output callbacks and one
nonzero output frame carrying a known word from the active P55440
descriptor. That fixture executes the original P55257 output and meter
branch to P5525D. All 64 shaped words in the physical Y ring match. The
fixture holds the clock through that prefix, then restarts the actual
clock at P5525D and retains the native output journal into the clocked
wait. No fixture adds a TFS edge or changes the peak word during the
poll. The native calls performed zero allocations.

The first compile failed because the test alias conflicted with the
system `wait` symbol. The earlier successful wait-only test checked
81,254 values without the active output prefix. The final
`wait-esai-ring-o2-01.json` and `wait-esai-ring-san-01.json` receipts
preserve the genuine firmware and archive provenance, original device
logs and scratch cleanup.

Use `--wait-esai` on the same reference command with a fresh receipt. The
sealed test uses bounded fixture RAM and an instruction-clock ESAI setup.
The original board provides every prelude deadline, with HDI, timers and
DMA inactive. The original hardware model can take the earliest deadline
from any of those peripherals or an external board callback. This check
does not qualify that shared scheduler for active sources.

This fixture validates transfer from the physical Y ring to X ESAI TX.
The reference's primary stereo also adds the second DSP's marker-aligned
ESAI1 contribution to the master TX2 two-slot stream. The [main stereo
decoder](ti2-native-stereo-output.md) independently matches that formatter
for supplied packets. The four-slot wait fixture does not generate the
matching two-DSP packet pair or connect the OSC work buffer to its physical
descriptor. Both plugin render paths still need that continuous handoff
and delivered PCM checks before the remaining audible generator fallbacks
can be retired.

## Linked wait and host PCM

`Poll::stepLinked` prepares the peer receive token and the primary queue
capacities from the retained transport, then runs the same CPU step as the
direct wait. It publishes the serial effects only after the ordinary or
interrupt step has succeeded. Rejecting a frame shape leaves the CPU,
port clock and transport at the original retry boundary.

The six-scene O2 and ASan/UBSan comparison passes 125,605 exact checks
with genuine MMU mapping and zero emulator faults. The fifth and sixth
scenes use the original two-slot master X output and an explicit synthetic
inactive slave input. They yield two stereo samples equal to the original
TX2 callbacks and test a one-slot frame rejection at the same CPU boundary.
The sixth scene also admits a real host receive interrupt while waiting.
The original and native handlers pop the same packet, advance the same
short-message pointer and return to the same waiting operation. Withdrawing
the host stability fact checks rollback of the pending request and packet
before the original interrupt is run. The clocked peer comparison separately
proves active slave audio and bidirectional Y control. The first expanded
wait receipt passed the numerical and rollback checks. Its MMU gate still
expected four mappings. The final strict gate requires six, one per
scene. Both completed comparisons removed their temporary builds.

## Shared board prelude

The stock native board prelude services ESAI and DAX before HDI, then
the timers and resource-clear DMA0. The deadline is the earliest of the
current device returns and the external callback hint. Use the actual
retired instruction count when admitting the prelude. When DMA0 fills the
IRQ queue or its completion store exceeds capacity, the same boundary can
be retried with the audio, host, timer and DMA states unchanged.

The `--board-prelude` original comparison runs the actual combined
peripheral call with ESAI transmit, host receive, timer overflow/compare
and a DMA0 completion due together. O2 and ASan/UBSan match all five
pending and delivered IRQs in order, the serial word, timer readback,
post-completion DMA control and the absolute deadline. A disabled-device
control checks the external callback as the earliest deadline. Both runs
use two genuine MMU mappings and leave no scratch artifacts. The native
test separately exercises DAX, all three timer counters and 13 requests
at one boundary, with late capacity rejection, exact retry and zero
processing allocations.

## Next producer timing

The retained P53842 return now enters native tempo processing through the
original P53105 and P53ED0 calls. The live selector reaches P53F00 and then
P53F1A. The first peripheral deadline is 78 retired instructions after
P53842. The P53F32 divide repeat has already started and retires as one group.
The board service runs at P53F34 after 83 instructions and 154 model cycles.
That visit emits no serial frame or IRQ in this scene. The native tempo
caller returns to P53107 after 86 retired instructions and 161 model cycles.

`canonical_tempo_frame::step` admits one ordinary retirement at a time,
including the full repeat group. It forwards staged Y-memory writes and
preserves the original return stack and condition codes. The board caller
retains peripheral deadlines and supplies ordinary admission. A rejected
admission leaves the clock, registers and write journal at the retry boundary.
The retained comparison validates every PC, register set, status, stack top,
retirement time and tempo write, then compares the full P/X/Y image.

P5311C publishes the tracked phase and rates in five ordered writes. Its
quiet continuation finishes at P53109, after another 21 instructions and
49 model cycles. The following P5319C pulse producer reaches its live
board prelude at P531B1, 124 instructions and 241 model cycles from P53842.
The original serial interrupt is serviced by the same native dispatcher used
for the output wait. The pulse service returns to P5310B after 25 ordinary
retirements and one interrupt.

The initial trace under the filesystem sandbox could not establish the
interpreter's shared-memory mapping. Its result served only as a diagnostic.
A separate selector comparison exposed a timing error in the untaken reset
branch. Both outcomes of that branch consume four model cycles. The first
joined pulse attempt also exposed the live interrupt at the next instruction.
The narrower quiet-board control does not exercise this interrupt.

The optimized retained run through P5310B compared 150,994,944 memory words,
65 waits, 195 serial frames and 2,048 cached source reads. The separate
`--tempo` O2 and UBSan controls each compared 1,260,896 values across 448
selector and pulse cases, including 224 nonzero pulses, 224 silent pulses,
and 33 directed limited transfers. The focused
native test checks missing RAM, a deferred board prelude, full-journal retry,
actual repeat arithmetic and zero allocations.

This span advances the continuous source replay. Ordinary MPC and VST3 audio
still use the current oscillator paths listed in the [fallback inventory](ti2-native-source-pipeline.md#remaining-fallback-removal).
