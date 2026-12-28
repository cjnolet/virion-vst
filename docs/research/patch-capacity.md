# Patch complexity and note capacity

Virion on MPC has a **hard cap of 16 synthesis voices per engine bank**.
Compatible polyphonic patches can use 1–4 banks with Engine Thread
enabled. Each additional bank contributes 16 synthesis voices.
A synthesis voice is one Unison lane. A note uses one to eight lanes,
and each lane can contain several oscillators or HyperSaw partials. TI2's 16
multitimbral Parts are a separate concept.

The Settings complexity score starts with the inverse of **unrounded**
remaining resource capacity. It multiplies that cost by estimated note
occupancy for a one-second held note plus its AMP release. With a negligible
release, Unison 3 is about ×3 complexity and 33.3% reference capacity. A
one-second release makes that ×6 and 16.7% in the same reference pattern.

The Settings bar fills as estimated reference capacity falls. Its normalized
fill is `1 − 1 / score`, so ×1 leaves it empty, ×2 fills it halfway, and ×8
fills it 87.5%. The percentage describes the reference pattern, while the
note-limit readout shows how many slots the allocator can admit.

Access’s Quickstart, printed pages 41–43, documents a five-level meter and
individual polyphony reductions. Page 42 explains that longer release tails
can make the active voice count stack up. The one-second reference pattern
and reciprocal display are Virion estimates. [Access TI Quickstart](https://www.virus.info/download/199)

| Patch feature | Remaining capacity factor |
| --- | ---: |
| Unison N | 1 / N |
| Any selected Analog filter | 1 / 2 |
| OSC3 enabled, represented by nonzero OSC3 level | 3 / 4 |
| Any selected Wavetable PWM, Complex Grain or Complex Formant generator | 1 / 2 |

Virion applies each feature penalty once per patch and multiplies the factors.
This combination is an explicit **Virion approximation**. Simple Grain and
Simple Formant do not receive the Complex penalty. Unselected advanced-source
metadata does not create a penalty. OSC3's factor uses its level because Virion
does not currently retain an independent live OSC3 Off selector.

Voice Budget defaults to On. The allocator floors `16 × remaining resource capacity`
once per bank and admits at least one note per bank. For example, with Unison 8
and no other penalties, 1–4 workers allow 2, 4, 6, or 8 notes respectively,
using 16, 32, 48, or 64 synthesis voices. With Voice Budget disabled, each bank
admits up to `floor(16 / Unison)` notes. Mono, Hold, and patches with
Portamento use a single bank. A mono patch reuses one note slot. The Engine Workers knob
defaults to two. Worker-count changes apply live at a safe bank transition.
Voice Budget changes apply when
host audio next resumes. If a live Unison increase exceeds the hard
lane limit, excess notes retire immediately in the established stealing order.
Each retired note fades from its last stereo sample without processing more
synthesis lanes. Changes to the other patch penalties only affect new note
admission. The compatibility API `activeVoices()` counts notes. The occupancy APIs are
`activePolyphonicNotes()`, `unisonVoicesPerNote()` and `activeSynthesisVoices()`.

Settings shows **Usable notes** and **Voice limit** in separate rows. The Usable
notes row sums the per-bank patch-adjusted limits reported by the render engine
and shows that sum out of the combined
synthesis voice budget. Held notes and AMP release tails both occupy slots. A pending
worker selection shows a second count after the arrow for the selected pool.
Patches that require one bank show the one-bank calculation. New notes
use spare slots across all active banks before stealing. When
all banks are full, Virion replaces the quietest releasing note across the pool,
or the oldest note if none is releasing. Matching note-offs release one surviving
copy at a time even when a repeated pitch spans banks.

The render coordinator can process short spans inline when they contain up to
16 active synthesis voices in total. Above that count, each bank renders on
its own thread, including spans split by MIDI, arpeggiator events, or output
rate conversion. Mix and shared effects run on the coordinator after the
banks finish.

Eligible polyphonic arpeggiators schedule generated notes on one clock at
the synthesis sample rate. Those notes use the same allocation and release
rules across the active banks. In Arp Matrix mode, the played notes go to the
voice banks. Each bank reads the same Arp source, including in note-generating
modes. When modulation targets the arp's length, swing, or pattern, the
coordinator finishes rendering the earlier samples so the newest sounding
note's control updates reach the shared clock before it schedules a step.
[MPC Engine Workers and arpeggiator polyphony](../engine.md#mpc-engine-workers-and-arpeggiator-polyphony)

The **Active** readout samples occupied note slots and their Unison voices
from the renderer five times per second. It includes held, sustained, and
releasing notes. Reusing a release slot appears as **Release tail reused**.
The red **Voice Steal** light indicates a held or sustained note was replaced.

Polyphonic patches with effect modulation can share the effects bus across
banks. The bus takes matrix offsets from the latest active note, using its
global allocation order and updating only on that note's control ticks.

The release estimate uses the recovered AMP coefficient and nominal quiet
level when envelope tables are available. Portable envelopes use their stored
time in seconds. The estimate assumes a full-level note-off and settled
controls. Filter and effect tails have separate lifetimes. The Settings FX
count reflects settled global module admission. Feedback, live modulation,
resource/backend choice, block size and scheduling also affect measured CPU.

The previous integer work heuristic remains available as a diagnostic API. It
no longer determines this capacity estimate or note admission. Historical CPU
reports using that old admission policy remain historical measurements; fewer
admitted notes are not evidence of a faster synthesis kernel.

The generated page order separates OSC and FILTER and places SETTINGS on the
sixth and final function key. Both ARP banks share the ENV/LFO/MATRIX group's
fourth and fifth substeps, preserving all 32 step controls and Q-Link targets.
This avoids relying on an unverified seventh function key. The current layout
still needs device acceptance; the repeated-OSC-visit slowdown is not yet
causally attributed to the native MPC widget lifecycle by the desktop simulator.
