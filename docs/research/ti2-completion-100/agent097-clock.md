# Canonical note-time LFO clock alignment

`ti2_canonical_source_init.hpp::alignClock` implements P56119/P56125. It takes
actual program R1 and input Y1/Y0, resolves the real part through X(program+3E),
publishes X0/Y0, visits all three part LFOs at offsets0/8/16, and selects the
returned program through the shared P24C/P113 owner. The returned registers
include actual R1/R4/R2/N1/N2, changed R0 when applicable, and Y1/Y0.

Each clocked lane searches the actual current canonical X56148 ratio table and
reads X53EB7/8. The four unsigned/signed multiply stages retain the original
intermediate low-word handling and floor shifts. Final countdown and phase
stores use their original distinct transfer rules. Unclocked lanes do not read
ratio or tempo resources. Source/memory absence and write-capacity failures
leave the caller journal and returned register object unchanged. The processing
API allocates nothing and owns no duplicate tempo, phase or resource state.

Original O2 and UBSan checks cover4,096 scenarios each, all three clock gates,
all22 authored divisions, arbitrary mutable high/low ratio words, signed tempo
pairs, prototype/external and boundary-crossing part bases, and loaded/detached/
null program contexts. They compare4,184,064 canonical words/registers per build
with zero error. Native tests check sparse reads, no unclocked ratio access,
missing-data/capacity rollback, journal value ownership and zero allocations.
The first original run exposed the P113 scratch R2 return omitted from the
initial result contract; the corrected implementation passed the unchanged
cohort. Both failed and successful receipts remain private.

This is the clock-alignment component required by actual note admission. It
does not complete P564CB, activate normal MIDI rendering, establish complete
TI2 sound parity or qualify hardware. Firmware, tables and decoded instructions
remain private. DSP Lab owns temporary compiler workspaces and removes them.
