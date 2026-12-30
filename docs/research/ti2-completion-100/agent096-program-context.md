# Agent096 shared canonical program selectors

`ti2_program_context.hpp` owns original P113 selection, P24C part selection and
P124 descriptor offset. Selection and descriptor-bank loading are separate
operations. Actual X54132 selects the original identity; a selected identity
matching loaded X54133 maps callee R1 to X1F38. P24C reads actual X(part+126),
returns immediately for null, otherwise publishes actual X(R1+2) to X54136.
P124 reads actual X(R1+27) before clearing returned R2 when selected equals
loaded. `Selection` retains rawDescriptor, actual callee r1 and optional
selectedDescriptor; null P24C leaves selectedDescriptor unavailable because the
original did not read or update that global.

The API consumes `Read(wave_cache::Space,unsigned)->optional<int32_t>` and the
existing canonical 8192-entry journal. All reads forward earlier staged writes.
No bank copying, callback, allocation or retained pointer occurs. Failure
preserves the incoming journal and result. Stores may initialize destinations;
missing original reads reject. External physical aliases use the established
canonical key. `partY` implements actual P1D6 address mapping only.

The genuine-MMU OsTIrus original checker executes the actual supplied firmware
P113/P24C/P124 instructions. It passes 36,864 exact checks over 12,288 scenarios
in both O2 and UBSan builds, including null, X1F38, loaded and detached original
identities. Native tests verify staged forwarding, atomic publication,
missing-memory/capacity rollback and zero processing allocations. This is
selector qualification, not full program construction, note or audio parity.

The early focused export includes this header, its original/native checks and
this note. Firmware, seed images and decoded disassembly remain private;
DSP Lab workspaces remove disposable binaries/seeds after each run. Source
hashes, library/firmware provenance and replay commands are retained privately
under `private/ti2-completion-100/agent096/`.
