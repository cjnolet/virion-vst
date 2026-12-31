# Joined native TI2 per-voice control producer

`ti2_canonical_voice_controls.hpp` now composes the complete envelope, LFO and
matrix source-word sequence. It executes the recovered envelope/follower prefix,
then all three LFO visits, the third-LFO fade, dynamic matrix fanout and assigned
LFO fanout against one provisional canonical-memory transaction. Its outputs are
canonical RAM and the seven Y7..YD source words. Firmware volatile register
results and stack/status state are deliberately outside this native word API.

The LFO kernels accept current canonical resource views through `serviceWith`.
Their existing decoded-resource `service` entrypoints retain the same signatures
and arithmetic. Live sine/exponential/inverse curves, custom descriptors and
custom samples are read from the pending canonical epoch; shared random waves
consume the actual X4C000 word. Clocked visits use the current descriptor
countdown/coefficient, X1F74 and executing R6, including first-vector retrigger
and its scratch publication. No host tempo, independent RNG or captured voice
snapshot fills missing inputs.

The envelope prefix's returned physical cursor determines the LFO state cells,
including when follower selection changes that cursor. Each LFO publishes its
actual phase/history changes before the next stage reads. The third-LFO fade
and source projection happen before matrix processing, and dynamic receivers
can affect the subsequent assigned-LFO notifications. A late read, receiver,
source or capacity failure preserves every preceding envelope, LFO, matrix and
result-word update for retry. No processing allocation is introduced.

## Engine binding

`Engine::serviceTI2CanonicalVoiceControls` uses the immutable receiver and matrix
resources already bound by `configureFreshTI2CanonicalControls` with a matrix
resource. The binding is shared with canonical source initialization and control
ingress. It borrows those resources for one synchronous call; it adds no second
resource bank or new allocation to the Engine object or processing call.

Engine worker copies remain unbound. Moves transfer the existing binding, and
panic/rate changes invalidate access through the existing lifecycle. Failed
setup preserves the prior binding. Missing setup or an unsupported Engine rate
returns `unprepared` and preserves the caller's transaction. The current binding
requires the existing 48 kHz canonical Engine setup.

The executing caller supplies actual canonical RAM, pending writes, original
register inputs/address policy and DSP timing. M0..M5 must be linear and the
control shift must be 0..7; other contexts reject. This is an executing control
endpoint, not inference of original scheduling from ordinary native samples.

## Qualification

Firmware SHA-256:
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.

The original executes the uncut control routine through a normal call/return
sentinel. The primary candidate retains an independent native memory bank from
the genuine MMU fresh-allocation fixture, ordered loader/initializer stores and
its own journals. Updated reference memory is never fed back to the candidate
between visits. Fresh zeroes belong only to this explicit reference fixture;
production canonical readers still reject absent words.

Final optimized and undefined-behavior-sanitized runs each passed:

| Cohort | Visits | Exact tracked-memory/source checks | Maximum error |
| --- | ---: | ---: | ---: |
| Joined envelope/LFO/matrix producer | 3,456 | 22,407,044 | 0 |
| Existing deterministic clock/shared LFO suite | Separate retained-state cohort | 13,812,736 | 0 |
| Existing remaining-wave clock/shared LFO suite | Separate retained-state cohort | 13,812,736 | 0 |

The primary cohort uses seed 100011 and 1,024 authored fixture scenes, all 55
physical identities, internal/external parts, all seven LFO shapes, clocked and
unclocked operation, follower/stereo/shared context and retained source state.
A 512-word source vector supplies coherent geometry for shifts 0..7. Up to four
successive visits use their corresponding frame offsets/modifiers; larger
per-pass vectors admit only their real remaining pass count. Input status is SR=0.
Fourteen live controller/LFO/Panorama destinations are exercised:
1,10,68,80,136,67,79,135,71,83,69,81,72,84. Custom selector changes within the
receiver fixture use its explicitly authored selector 0.

These are finite, authored word-level cohorts. They do not qualify every
program, all 512 parameter states, arbitrary incoming DSP status/address modes,
full-preset sound, wrapper behavior, hardware CPU or normal renderer activation.
The seven source words and tracked canonical memory are the interface outputs;
matching firmware volatile registers is not claimed.

The existing default-render preservation probe also remained byte-identical
against `6075084`: 15,360,480 output bytes across five sample rates, four host
block sizes and both procedural FX modes, including edits, releases and panic.
This is a same-platform compatibility cohort, not TI2 audio parity.

Native tests cover initialization, unsupported sources/receivers, invalid
addressing context, first/middle/last read failures, exact rollback/retry,
capacity and zero allocations. The Engine endpoint is compared with the direct
producer, including copy, move and rate-change behavior.

Reproduce with the pinned DSP Lab environment:

```sh
python research/check_canonical_voice_controls.py \
  --firmware /path/to/local/TI2.bin \
  --original-source /path/to/local/gearmulator \
  --original-build /path/to/local/reference-build \
  --output /path/to/fresh/private-receipt.json
```

Repeat with `--ubsan` and a fresh receipt. Existing compatibility recipes are
`research/check_lfo_clock_source.py` and
`research/check_lfo_remaining_waves.py`, with the same path arguments.
Receipts in `private/voice-controls/` retain source, binary, seed, resource and
library hashes, dependency identity, commands, results and cleanup. Genuine MMU
mapping and clean reference diagnostics are required. DSP Lab workspaces own
and remove extracted seeds, resource files and compiler products. Raw static
inspection output is removed after preserving hashes and reproduction ranges.

The full `make -j6 all test` gate passed against the final source hashes
(202 compiler invocations), including ordinary Engine audio/lifecycle/
allocation, canonical control/source/output, preset/import, CLI and extraction
checks. The receipt confirms removal of the temporary build workspace.

## Remaining renderer work

The producer can now feed the recovered primary-source frontend in one Engine
transaction through `prepareTI2CanonicalPrimarySource`. See the
[primary frontend checkpoint](ti2-native-primary-frontend.md) for the canonical
memory/noise bridge, qualification and source-vector boundary.

The complete control producer is now implemented and bound at Engine's canonical
endpoint. Ordinary `Engine::render` still uses its existing synthesis and
modulation paths. It does not yet create and continuously run the complete
canonical startup/program/voice graph. Actual note allocation, oscillator/cache
production, quality/Unison scheduling, audio-chain sequencing, retained graph
lifetime and MAIN effects still need to be connected to ordinary streaming.
This change does not complete removal of all production fallbacks.
