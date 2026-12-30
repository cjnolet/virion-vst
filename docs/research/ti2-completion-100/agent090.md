# Investigator090: actual cache budget and DMA event service

Implemented `ti2_wave_cache_service.hpp`: explicit value-owned continuation for
P5FBAB/P5FBAC/P5FBBD through pending selection, workspace save, packed decode,
metadata, all FFT bands, budget yields/resume, final restore and spectrum release.
It composes086/087; no audio approximation, invented spectrum, timer-based budget
or synthetic DMA completion is used. Code requires the published DSP Lab
4c2807e9a1a039317093629e477d3c9ef69a6de6 addressing dependency.

The service stages one original published prefix per call. Actual R7, canonical
memory, resource-manager state and genuine hardware-event fields remain explicit
inputs. The outer owner serializes journals and event admission. Age-row
continuations permit genuine vector18 IRQs between original queue publications.
The DMA adapter checks issued token and original hardware fields, already-visible
payload, saved IRQ registers, queue shape and original linear Y4C. CPU reclamation
is a separate operation, preserving the original interrupted-prefix boundary.

## Qualification

The maintained `research/check_wave_cache_service.py` passes O2 and O1+UBSan
against genuine-MMU OsTIrus firmware execution, empty stderr, no emulator faults
or fallback. Each build passes638,446,660 exact comparisons, including1024 budget
boundary cases,12900 age-row visits,727 genuine DMA interrupts,405 CPU
reclamations, all100 source identities and1014 actual frames.373 service
invocations include273 original budget pauses/resumes. Source0 retains the
original static-wave identity and produces zero cache frames; the99 packed
sources account for the1014 actual frames. No fitted gain, timing or alignment.

Synthetic and authenticated native fixtures pass late missing-tail rollback,
invalid actual registers, stale DMA token, busy hardware rejection, incomplete
payload rejection, pending-vs-completed CPU reclamation, cursor/memory copies and
zero processing allocations. Final sources and installed headers are hashed;
all scratch directories are removed by DSP Lab workspaces.

## Retained development failures

Initial age-row loop alignment and CPU reclamation ordering were fixture defects;
original instructions resume before the age call, and CPU reclamation must wait
for the admitted published IRQ prefix. IRQ probing established the actual long
interrupt entry rather than assuming DB5; the entry can be DB5 or DB7. Full56 A
required the emulator's dedicated8-bit A2 accessor, since its24-bit accessor
returns zero for A2. The retained development receipts document these corrections.
The first maintained gate ran inside the sandbox, where shm_open was blocked;
the gate rejected it despite zero numeric mismatch. The permitted genuine-MMU
reruns passed both modes. Assertions and reference-validity checks were retained.

## Integration limits

This service does not claim normal Engine playback, source compiler binding,
physical host timing, voice quality/outer Unison or device qualification. The
outer compiler/renderer must supply the canonical owner, actual scheduling/R7
context, real DMA events and serialized transaction publication. Detailed
ownership/error semantics are in the accompanying runtime documentation append.
