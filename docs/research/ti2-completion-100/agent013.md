# Agent013: original musical clock dependency chain

Actual investigator `/root/agent013_musical_clock`; exclusive slot-c baseline
staged tree `90553fe68a5f4d9aef030a8e99f46b6b609cfc3b`, HEAD `86c8168`.
This adds an isolated raw-word producer and tests. Engine, Patch, effects,
resources, schema and UI are unchanged by this investigator.

`ti2_musical_clock.hpp` implements the following original TI2 operations:

- P53ED0..P53EF5: signed48 phase tracking, signed56 wrapped correction, nominal
  rate clamp, exact fractional truncation and extension-triggered phase clearing.
- P53214/P53F50/P001A8: Single tempo Q16 interpolation, using two explicit
  authenticated private endpoint words. P53F62..P53F6E converts the coordinate
  using original Y44 sample-rate scaling and retained Y53F82 ratio.
- P5319C: folded phase/history comparison and raw XB54 pulse. P53141: secondary
  phase/reset state and subdivision, including its condition-code-dependent
  early returns. Short immediate FF means signed -65536, not integer255.
- P5586E..P55884: retained clock scale approaches the capped graph difference
  by16 per service. P514DE..P514E8 latches primary reset from the negative part
  counter; P5635E/F clears that latch. P5313A resets only the secondary pair.

`advanceAndProduceMusicalClock` composes phase advancement followed by pulse and
secondary production atomically. Its output directly matches the existing
`musicalService`/runtime raw-word contract. Tempo changes preserve histories;
scale advancement is a separate operation after clock generation, matching
P53842 then P53846. Invalid external inputs leave the composed state unchanged.
Processing allocates nothing. No BPM, PPQ, wall-clock duration or transport
lifecycle is invented; C++ zero initialization is explicitly only storage.

The original interpreter checker passes **712,703** exact output/history-word
comparisons: 500,000 producer words, 100,000 phase words, 7,119 tempo mapping/rate
words, 40,048 lifecycle words and 65,536 words in an ordered8192-service sequence.
The seeded arbitrary-state cohort uses MT19937 seed0x5319C, directed fullscale
secondary-reset cases and signed-unit/control extremes. The ordered sequence
changes raw tempo every64 services, exercises dynamic scale graph inputs, and
latches/clears primary resets. Native O2 and UBSan tests pass phase rollover,
reset independence, atomic rejection, fractional tempo mapping and100000
allocation-free composed services. Compiler flags include C++17, O2, warnings
as errors; UBSan uses no recovery. DSP Lab owns every temporary workspace.

The oracle executes actual OsTIrus/Gearmulator DSP interpreter routines with the
owned firmware loader words. The final run reports successful MMU mapping. This
is a single-interpreter component cohort, not a two-DSP booted audio render,
live512-byte program-readback cohort, full-patch fidelity or hardware result.
Original firmware SHA256 is
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
The public scalar receipt identifies source/input hashes and results; private
receipts retain exact commands and logs. No firmware/table/audio resource is
included. Development used the explicitly selected sibling DSP Lab headers;
the shared dependency still needs the root campaign's publication/pin process.

Two failed interpretations remain in private receipts: a missing signed56 mask
was rejected by DSP Lab's strict sign extension, and FF was initially decoded
as255 rather than the DSP short-immediate word. The former sandbox attempt also
reported MMU backing-store denial and is not admitted evidence. Subsequent runs
used the required escalated mapping permission. All corresponding temporary
binaries were removed through `audio_workspace`, including failed attempts.

Engine integration is still unfinished. The producer needs authenticated private
tempo endpoint words at53F7F/80 and Y44 from the original rate row (4F05A44.1k,
4F05E48k). Existing agent008 boot observations authenticate the adjacent rate
row selector, but this investigator did not add a new booted Y44 observation.
The checker uses original row words directly, without publishing them.

The remaining graph lifecycle must supply dynamic X5413B and Y2A and preserve
scale update order; freezing scale1023 is unsupported. X5413B is updated by
P54B1E..P54B31 from X54A2C, Y2A and X54144. Y2A and its span exponent Y2B
change through P54AB6/P54AE2/P54B0C (including graph/load adaptation), with
additional temporary swaps atP543E2..P543FE. P53840 calls P5F236 before the
clock and P53846 calls P5586E afterwards. These are the next scheduler leads.

For internal-clock dispatcher states P53F00/P53F1A/P00101, the rest of P53ED0
only updates separate tempo smoothing/reciprocal outputs EC1..EC4, not the
phase/rate inputs consumed here. Those outputs are not implemented or claimed.
MIDI-clock acquisition/event ownership remains separate: P54011/P5404C and
P540D6/P53F92 alter the tracked target/nominal state; transport start/continue/
stop paths include P54081/P5408F/P5409A/P540A6. Do not treat a host transport
boolean as those raw events. Primary latch ownership and the actual original
startup event sequence also require integration proof. These limits leave the
whole Smooth Quantise feature open; they are not fallback approximations.
