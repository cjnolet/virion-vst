# Native audio peripheral integration

`Engine::serviceTI2CanonicalAudioPeripherals` and
`Engine::dispatchTI2CanonicalAudioInterrupt` now compose the recovered native
ESAI clock, both X/Y interfaces, DAX transmitter, request FIFO and concrete ESAI
handlers on one retained `canonical_audio_peripherals::State<Capacity>`.
Production executes native C++ only. The existing recovery components were
reused without changing their algorithms; their register, memory and addressing
dependencies match this candidate byte for byte.

This is a qualified audio-device section, **not complete TI2 playback**.
Ordinary `Engine::render` still does not construct and execute the complete
canonical boot/MIDI/voice/control/main-loop lifecycle. No frontend control is
newly certified by this integration, and the strict mapping gate remains open.

## State, units and publication

Default construction establishes no device history. Each clock/interface/DAX
owner and the arbiter require their actual checked preparation inputs. The
executing CPU supplies retired-instruction and original-model-cycle counters,
mode, prevention and complete request history. Neither host samples nor wall
time supply these counters. Clock periods come from the actual configuration;
there is no default 2133-period admission or invented instruction/cycle ratio.

One audio prelude refreshes DAX clock inputs, runs both ESAI transmitters before
both receivers, then runs DAX and appends its request after ESAI requests. It
retains serial and digital frame words, read-clear/status changes and request
order. The returned `audioDelayInstructions` covers this section only. HDI,
timers, resource DMA and the rest of the board still require their own actual
service in the same CPU prelude.

The entire section commits together. A late DAX sink block or request-capacity
failure preserves the clock, serial buffers, DAX frame and FIFO. Returned
effects remain provisional unless `status == applied`; the caller publishes
successful effects once. Unknown active ESAI DMA listeners reject explicitly.
No missing receive frame, sink capacity or peripheral word becomes silence or
an empty successful callback.

The interrupt endpoint uses those same interfaces, transmitter and FIFO. Its
caller supplies actual status/PC, fixed-body code provenance, request completeness
through return and an instruction budget. The real native handler updates R7
and the ring pointer and returns exact instruction/model-cycle deltas. RTI
prevention and a fast pair's interrupted ordinary-instruction obligation remain
explicit. The owner does not retire that instruction or generate another tick.
DAX requests can be queued, but their unimplemented selected handler remains
an explicit rejection in the ESAI dispatcher.

All processing storage is bounded and caller-owned, with no heap allocation.
Capacity, missing input, unknown code/mode, backpressure and overflow preserve
the incoming state and journal. Setup and resource ownership stay separate from
the processing calls. Copying a state does not certify its startup provenance.

The earlier `Engine::processTI2CanonicalEsaiInterrupt` endpoint remains a
CPU-body API with an explicit SSH/SSL frame and stable RAM/I/O observations.
It returns ordered peripheral commands; it does not update a concrete device
or admit an interrupt. The new stateful endpoint supplies that concrete join.

## Qualification

The current published DSP Lab pin is
`a5805e7b7645f9d62a6ecd4030991bab52bf9edf`. It supplies the existing event clock
alongside the indexed/latest/ordered journals required by this branch. No shared
environment or DSP Lab checkout was modified. Installation was noneditable from
the full remote revision. A sixteen-device cohort requires sixteen genuine MMU
initializations; the reference checker verifies every one.

The original comparisons use firmware SHA256
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a` and
provenance-verified full-interpreter archives. Optimized and UBSan comparisons
each pass the combined cohort with zero error:

| Observation | Count per build |
| --- | ---: |
| Independent original device fixtures | 16 |
| Explicit component-counter steps | 16,384 |
| Serial clock ticks | 11,584 |
| Serial output frames | 10,505 |
| Digital output frames | 7,928 |
| Receive callbacks | 9,938 |
| Source requests | 42,616 |
| Actual queued X-sync handler through RTI | 1 |
| Exact checks | 853,137 |

Counter histories in this peripheral cohort are declared component inputs,
incremented on the original DSP and observed on both sides. They do not qualify
ordinary native CPU timing. Serial/digital words, callback order, deadlines,
read-clear/status words and per-source pending flags are checked independently.
The retained X-sync case runs the untouched original queued vector and handler
through its real return, including register/ring-pointer and counter checks.

The separate seven-body ESAI CPU cohort passes 448 scenarios, 1216 ordered
peripheral commands and 469,781,056 exact memory/register/return checks with no
differences. It uses explicit concrete receive snapshots and actual ESAI/DAX
transmit captures; it does not qualify clock or queue admission.

The final sources pass 31 dependent UBSan contracts and 14 audio/resource
ASan/UBSan contracts. The same-platform renderer comparison against the
hash-authenticated pre-join source and old dependency is byte-identical across
15,360,480 bytes: five rates, four block sizes, both effects paths, edits,
release and panic. This establishes preservation, not TI2 sonic parity.

Earlier failures remain recorded: an invalid custom-peripheral fixture, missing
original PLL/DAX clock setup, a mask change at an already serviced boundary,
and the checker's one-device MMU expectation. No numerical tolerance, frame
comparison or processing law was relaxed to resolve them. Test workspaces,
native binaries, seeds and comparison output are removed after validation.

Reproduce with the pinned environment and fresh receipts:

```sh
python research/check_canonical_program_supervisor.py --audio-peripherals \
  --force-interpreter --firmware /path/to/local/TI.bin \
  --original-source /path/to/local/gearmulator \
  --original-build /path/to/verified/interpreter-build \
  --output /path/to/fresh/audio-peripherals.json
```

Repeat with `--ubsan`. Use `--esai-irq` for the CPU-body cohort.
The maintained native tests participate in `make ti2-completion-test`.

Remaining work includes full startup and continuous CPU/board ownership, active
DMA/host/timer composition, canonical note/program/voice scheduling, ordinary
streaming activation and unresolved frontend consumers. Envelope3/4 and the
original post-effects Patch Volume cannot be declared complete from this
audio-device section. Full-preset sonic acceptance, linked desktop validation,
MPC ARM binaries and device qualification remain separate gates.

See [the integration receipt](../validation/ti2-native-audio-peripherals.json)
and [the overall mapping ledger](ti2-native-control-mapping.md).
