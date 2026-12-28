# Static polyphonic glide across render workers

HyperLd QR imports raw portamento 1, Poly key mode and ARP Off. The original
worker guard rejected every nonzero portamento value. Selecting four workers
therefore left the actual allocator at one bank; the `/16` display was accurate.

The correction supplies the globally previous note's **current** pitch when
admitting a new note into a bank. The coordinator reads it after the preceding
render span has completed, before the destination slot is reset. Each voice
continues advancing its own existing glide and control clock. Consecutive MIDI
events at the same offset also share the updated history. The implementation
does not replace this history with the previous MIDI key or change portamento.

The coordinator retains the owning bank after note-off and All Notes Off,
including the last voice's pitch after its envelope retires. Idle bank-count
changes transfer that pitch before retiring banks or clearing note assignment.
Panic and key-mode resets clear history. A live primary voice remains the history
owner when possible; only a retiring helper needs a frozen transfer.

`supportsParallelVoiceBanks(true)` explicitly opts into this admission protocol.
The default call retains its previous restriction, including the callback-rescue
guard. Mono, Hold, modulated portamento, arpeggiated portamento and experimental
fine drift retain their single-bank restrictions. No Patch fields, saved values,
parameter mappings, gain laws, note caps or latency settings change.

## Qualification

Baseline: `0dc28cf4b58789937bb1c1faf0f43a7bfdd4feff`.
The authored four-worker/raw-portamento-1 regression fails on that baseline.

- Core glide history matches the single-bank current pitch exactly at
  44.1, 48 and 96 kHz with raw values 1, 64 and 127. Cases include overlapping
  and same-offset notes, duplicate keys, released voices, idle bank retirement,
  panic, key-mode changes and MIDI note endpoints 0 and 127.
- Twenty-seven detached-note recipes use the actual four-bank worker pool,
  Unison 1/2/8, the three rates and three portamento values. Both stereo float
  outputs match the single-bank reference exactly. Note admission allocates
  nothing. ASan and UBSan also pass this cohort.
- The MPC coordinator regression compares current pitch against a matched
  single-bank Engine through offset events, natural release, All Notes Off,
  All Sound Off and idle worker changes 4→1→4→2→1→4.
- Original resource-backed HyperLd QR uses **16 usable notes / 64 synthesis
  voices** with four workers at 48 kHz and 44.1 kHz. Each bank admits four
  notes under its existing patch budget. The full Patch is unchanged and no
  voice is stolen before the combined capacity is reached.

The matched reference must include the actual resources and control state.
The first resource-backed test used only the same Patch and produced a
different envelope retirement point. The corrected fixture uses the existing
bank preparation and idle synchronization APIs to match resources and controls.
Its effective TI AMP raw release is 57; the displayed approximate
release `.076` is insufficient to predict its lifetime. The test renders until
natural retirement, with exact pitch assertions on every block and a bounded
21.85-second synthesis window. Original failed runs are retained in the private
protocol; no comparison tolerance was relaxed.

See [validation](../validation/polyphonic-glide-workers.json) for final test
statuses and source hashes. Local raw logs and compiler arguments are retained
under `private/poly-glide-banks/`; disposable binaries and the owned resource
fixture are removed after validation. The original installed release and inputs
remain untouched.

## MPC polyphony and dispatch measurements

The first instrumented standalone SDK study on the MPC XL completed 66 paced
captures and 207,360 callbacks at 44.1/48 kHz, including startup, small blocks,
retriggering and eight-second holds. Every capture delivered its complete output
with no callback execution overrun or scheduled-finish miss. HyperLd retained
16 notes / 32 active synthesis lanes with four banks, versus four notes / eight
lanes in the restricted baseline. Both retain the existing 64-lane capacity;
the preset's resource budget permits four notes per bank. Unequal-note cases
measure additional capacity and cannot establish matched-sound CPU savings.

The study also found that four workers consumed more total process CPU on a
four-note chord. This exposed a dispatch boundary: 32 host frames at 44.1 kHz
produce 34/35 internal frames at 48 kHz, bypassing the old 32-internal-frame inline
threshold. Waking three helpers for these light requests was unnecessary.

The implemented correction expresses that threshold in host-frame geometry,
using `ceil(32 * sourceRate / hostRate)` with finite positive rates and bounded
storage. It also limits consolidation to one bank's current resource-weighted
note budget as well as its synthesis-lane cap. It changes scheduling only;
note admission, gain, source clocks, MIDI, controls and buffering remain intact.

A rate-only candidate reduced eight-note CPU use but increased coordinator
render time by 25.3%. Rather than discard the rate correction, the investigation
traced this to consolidating eight notes despite HyperLd's four-note bank budget.
The budget guard returns that workload to helpers: relative to the rate-only
candidate its render time improves 20.5%, with the expected increase in process
CPU. Separate eight-note contrast medians put the guarded version within 5% of
the original CPU/render costs; this is an **unpaired cross-contrast diagnostic**,
not an additional direct AB/BA measurement.

The frozen follow-up completed all nine contrasts, three alternating pairs each,
54 captures and 233,034 callbacks. Only the final, never-attempted eight-second
candidate capture used a separately authorized completion window; the first
window stopped at its original bound. No completed timing capture was retried.
Matched-bank native and ARM audio were exact, and every timed output matched
its own untimed ARM oracle. The resource-backed native engine/lifecycle suite,
27 extended boundary PCM recipes and Kiss Me budget controls passed.

| Workload | Median process CPU reduction | Median coordinator render reduction |
| --- | ---: | ---: |
| 44.1 kHz, 32-frame host blocks, four notes | 42.68% | 12.83% |
| Same geometry, 16 notes | 1.39% | 2.14% |
| 48 kHz, 32-frame blocks, four notes | 0.17% | -0.87% |
| 44.1 kHz, 128-frame blocks, four notes | 1.95% | 2.07% |
| 44.1 kHz, 32-frame blocks, 16 notes held eight seconds | 0.96% | -1.35% |

All candidate captures had zero missing output, execution overruns or
scheduled-finish misses, including startup. One original baseline long-hold
callback woke after its deadline; it took about 22 microseconds to process and
delivered all 32 frames. That scheduled-finish miss remains a failure in the
complete-cohort zero-miss gate. Both sides also recorded 21 startup and one
main/final-drain background render-over-period events. These are retained
separately: a background request exceeding one period does not by itself show
missing output when the configured queue has sufficient lead time.

The guarded four-note workload uses about 28.1% of one core in total process CPU,
versus 48.6% for the original four-bank dispatch in the paired contrast. The
16-note workload uses about 85.2%. This demonstrates added usable polyphony and
lower small-chord scheduling cost, not lower total CPU for every chord size or
universal zero-dropout performance. All device temporary files/processes were
removed; no installed plugin, application, transport or audio device was changed.

See [device results](../validation/hyperld-mpc-dispatch.json) and the retained
[capture scalars](../validation/hyperld-mpc-dispatch-captures.json). These tests
do not establish complete TI2 sonic parity, arbitrary overlapping-preset PCM
equality across bank counts, or in-project/listening acceptance. Shipping
ARM32/package/host qualification remains separate. The cumulative callback
counter changes remain isolated in `codex/virion-audio-health-priority`.

## Main integration

Integration preserves coupled-arpeggiator commit `57bb301`. Both coordinator
capabilities remain explicit: shared scheduler feedback works with zero static
glide, and shared static glide requires Arp Off. Ordinary bank callers keep
their previous guards. Fresh key-mode, arpeggiator, 27 exact detached-glide
recipes and the full resource-backed Engine Thread suite pass on the combined
source. See [integration validation](../validation/hyperld-main-integration.json).
Hardware timing above remains attributed to the frozen pre-integration binaries;
the combined-source checks are functional correctness tests, not a new timing run.
