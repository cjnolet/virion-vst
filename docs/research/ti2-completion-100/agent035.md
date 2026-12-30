# Agent035 — original phase-history cache

Actual investigator `/root/agent035_phase_cache`, exclusive slot-a, staged base
`22e238de4e34752859d2ae18c863111034a65173`. New owned source/test/checker/report
only. No Engine, Patch, effects, schema, build, installation or device changes.
This is the original phase-cache component for the automatic singleton event
backend; it does not complete source initialization or full instrument audio.

`ti2_phase_history.hpp` implements the original16 records of5 words at
X49A62..49AB1 and serial X49A61. P5308D clears all80 words plus serial, without
resetting the shared random owner. Each record contains timestamp, actual part
pointer, Xphysical+1A, Yphysical+20 and Xexpanded+5. Native note age, note number,
host frame position and floating oscillator phases cannot substitute for them.

P53045 selects the first strictly minimal timestamp below its initial
`0x7F0000` bound, decrements serial with signed24 saturation, and stores the
five-word release record. Equal minima retain the earlier record. If no record
beats that bound, original incoming R4 remains the destination. The API accepts
that actual five-word destination explicitly; absent it, this exceptional
case rejects without mutation instead of inventing a cache slot. These writes
must be propagated to the real part/owner memory by an integrating backend.

P5305F selects the first matching-part record with a strictly positive maximum
timestamp. **Equal maxima retain the earlier record.** It increments serial by2
with signed24 saturation on both hit and miss. A hit clears only the selected
timestamp and restores the three stored phases, preserving its part/phase
record and the unused random state. A miss obtains three P4FE7E outputs in
original order for the physical/expanded phase destinations.

P4FE7E reads actual X4C000/X4C001, adds them, and writes the raw accumulator
A1 to X4C000 and Y46AC3. This is signed24 wrapping, unlike the cache serial's
saturated accumulator transfer. `RandomState` requires explicit construction
from the original current/increment/output words and supplies no default seed.
It is **not** Virion's independent `OscillatorRandom`. Original noise kernels
P4FDF2/P4FE48 also own X4C000/1; their actual shared updates and service ordering
must remain connected in the full backend. This component does not create a
new random clock or claim to recover that entire noise producer.

The cache admits/restores complete caller-owned state by value. The caller
serializes access, supplies independent physical/expanded phase storage and
propagates an exceptional original-R4 destination when needed. All supplied
state words must be signed24. Invalid state rejects before mutations; a cache
hit does not validate the unused random owner. Calls allocate no memory, use no
floating arithmetic and add no invented scheduling or sample latency.

## Validation

`research/check_phase_history.py` reconstructs the user-provided OS5.1.7 loader
through DSP Lab and executes the original instructions in the OsTIrus DSP
interpreter. Seed350035 covers:

- 65,536 release scans, including strict ties, timestamp/counter rails and the
  original incoming-R4 destination branch;
- 65,536 admission scans, including positive, zero and negative timestamps,
  matching/mismatching parts, strict ties, cache hits and random misses;
- 65,536 additional original shared-random helper calls;
- 1,024 complete original80-word cache resets.

All cache, serial, phase and shared-random words match exactly. Both cache paths
also execute the original P1D6 descriptor restoration, checked for part pointers
on each side of its0x4000 threshold. One successful DSP MMU mapping, no stderr
or emulator faults. Native O2 warnings-as-errors/pedantic and UBSan pass lifecycle,
strict tie, counter rail, explicit external destination, invalid-state atomicity,
unused-random and zero-allocation checks. Initial original-checker compilation
failed one signed/unsigned PC comparison; the corrected final source passed.
The earlier passing receipt before the final explicit-state constructor is
retained as superseded evidence, not final source qualification.

Reproduce with the pinned DSP Lab interpreter:

```
python research/check_phase_history.py \
 --firmware '/path/Access Virus TI.bin' \
 --original-source /path/gearmulator \
 --original-build /path/build/reference \
 --dsp-include /path/dsp_lab/include \
 --output /path/fresh-receipt.json
```

The actual event backend must call admission before saved-work activation and
cache release before pending-release service, as coordinated with agent033.
Agent036 received the API for the separate P564CB initializer. Full original
source graph creation, shared-noise state production, voice retirement, ordinary
MIDI-to-audio integration, two-DSP boot/readback, MPC/hardware and whole-patch
sonic qualification remain outside this component. No native fallback fills
those gaps.

Private scalar receipts, commands, source/binary hashes and the failed compile
are retained under campaign `private/ti2-completion-100/agent035/`. DSP Lab
workspaces removed all owned executables and reconstructed seed files after
each run; cleanup was verified. No firmware, extracted tables or audio is in
the patch. Firmware SHA256:
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
