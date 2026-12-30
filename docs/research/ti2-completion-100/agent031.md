# Agent031 — physical voice/work event ownership

Actual investigator `/root/agent031_voice_work_ownership`, exclusive slot-b,
frozen staged tree `d7a309134c193f6597df7e44b4f843dda614c5cb`. New owned header,
native test and original-instruction checker only; no Engine, Patch, effects,
schema, build, shared DSP, installation or device changes. Single internal
voices only; Multi and external audio excluded.

`ti2_voice_work_owner.hpp` supplies physical55 metadata, exact saved context,
original note-off/pedal/retrigger transitions, generation-checked caller-owned
associations and explicit native storage failure. These are specialized TI2
ownership semantics, not a replacement generic scheduler. The existing DSP Lab
workspace mechanism owns disposable compiler outputs. All audio/source phase
and envelope computations remain integer original-word mechanisms.

## Executed findings

P5340B scans **55 physical slots** at `$50+i*$32` for Yvoice+2C=`FC0000`.
This is unrelated to native Engine slots or assignment to another DSP.
`firstFree` reproduces that scan and reports failure. `admitSingleton` applies
fresh singleton metadata after admission: original serial low-word increment,
part/note, exact P1B9 velocity word, broken old pair association and zero
singleton spread. It does not pretend to execute the still separate P5305F,
P55FE5 and P564CB source/graph initialization kernels.

The copy/clear count in P5441B/P54426/P5442F is `$15` **hexadecimal: 21 words**,
X1F77 through X1F8B inclusive. `Saved` retains all21, including opaque graph
resource/link words. `activate` reproduces the new bank fields from P54488..A7:
state040000, serial1, activity−1, supplied original Y17 gain and supplied
P5CCDB random result. `prepareSilent` reproduces P54667..683 and its zero gain.
Neither helper substitutes an invented PRNG or resource pointer.

P53570..599 matches actual part and note over the original X49236 scan count.
With part X117 zero its threshold is FF0000; otherwise zero. It skips states
at/below threshold and state050000. State030000 becomes020000; other admitted
matches become the threshold and receive X4923B off-velocity only when nonzero.
P535B3..C1 pedal-up changes same-part state0 toFF0000.

The real release chain is **not immediate AMP release on note-off**. P53632
converts physical FF0000 toFE0000 in the pending-release scan. P56517..51F,
reached through expanded-voice X33's saved work allocation, changes work current
state to020000 only when it was greater, decrementing original descriptor +4.
`EventBindings::servicePending` executes this chain on explicit generation-
checked physical/work associations. Missing/stale associations block that scan
without redirecting another voice. The caller owns the original scan phase and
stable program counter storage. P564B8..4CA retrigger resets activity to−1,
restores the part count and clears X1F84 when current state<=020000, raises
previous state to at least040000, then sets current040000.

PF51 compares current X1F7E with previous X1F7F. On a change to020000 it
increments X1F84; P563EC uses that word to switch AMP/filter descriptor pointers
to release. A change to010000 enters P543E2, subtracting
`0x20000 << min(6,adaptiveY2B)` from saved gain and flooring at zero. Previous
state stays unchanged on this fade branch. The graph runs under the temporary
clamped profile and restores the original adaptive profile afterward. This is
**not a state4 fade**, fixed per-sample fade or global commonfade. Changes from
previous>040000 request graph reconstruction. That action remains explicit.

PEF1..F00 advances the work's ring position modulo1536 and publishes the old
position as X54139. It uses actual original Y22, not the host block length.
Storage retires only on an explicit observed original retirement action; fade0,
note-off, native silence and elapsed samples never manufacture retirement.

## Validation and remaining integration

Final checker: successful **one-interpreter MMU mapping**; seed310031;
65,536 cases each for work dispatch/fade, release-work bridge, retrigger,
21-word load/save pairs and ring positions; 8,192 each for physical note-off
scans and physical55 admission selection, including no-free and last-slot
controls. All compared words match the original instructions exactly. Native
O2 and UBSan pass release→service→visit marker production, retrigger, pedal,
capacity exhaustion, stale generations and explicitly blocked associations.
Upstream emulator headers emit87 existing compiler warnings; native owned code
builds with warnings as errors. The initial isolated checker failure omitted
entry register prerequisites for the ring slice and initially interpreted work
state short-immediates as small integers; corrected entry/state domains are in
the final checker. The first sandbox run's shm fallback is superseded by the
final mapped receipt.

Direct coordination with agent029 supplies the API for its armed original-word
visits: saved gain→voice_control source fade; X1F84→AMP release gate;
advanceRing return→X54139; beginVisit profile→original vector context. No Engine
file was edited. Full automatic MIDI→word rendering remains **unproved and
unwired**: the root still needs original graph construction/admission decisions,
background scheduling/counter budgets, exact P53632 scan time, full retrigger
selector X49238, stealing arbitration, phase/resource startup and actual final
source words. These cannot be filled from a native16-slot allocation or an
arbitrary frame clock. `admitSingleton` is metadata support, not an assertion
that all original note-on initialization is complete.

This investigator ran no full two-DSP audio/readback observer campaign and
claims no full-patch sonic parity. Private scalar recipes, compiler and input
hashes, failed/sandbox/final receipts are retained under
`private/ti2-completion-100/agent031` in the root checkout; no firmware, extracted
snapshot or audio is in this patch. Firmware SHA256:
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
DSP Lab workspace cleanup removed all owned binaries/objects after each run.
