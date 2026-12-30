# Shared part snapshot and complete rebuild

`ti2_part_snapshot.hpp` implements actual P561EC over one canonical provisional
write journal. It selects the actual old descriptor's part through P257,
stages P52044's real saved stack words, services P51AA9 pending controls,
restores the selected descriptor, executes conditional P535F1/P535C2, allocates
and copies the E2 pattern and2D2 expanded part, replaces actual part pointers,
and executes the original per-instance resets. It never reads a captured live
snapshot as an initialization resource.

`part_snapshot::process(descriptor, Context, concreteReceiver, Read, Writable,
Journal&, returnedR1) -> Status` requires original descriptorR1, actual raw
Y1/Y0 and actual hardware return-PC/DO-stack words remaining after P52044
pops its own returnPC, supplied top first. Read is `(Space,unsigned) ->
optional<signed24>` and Writable tests the canonical encoded address. Every
read forwards earlier journal stores. Real stores can establish destinations.
No missing word is replaced with zero. Failure preserves the incoming journal
and returnedR1; processing allocates no host memory. The snapshot stores and
allocations remain provisional until the canonical owner publishes them.

Pending raw source descriptors call093's concrete CB4 receiver. Source64 uses
`receiveSustain` bound to096's actual `note_owner::processKernel(
sustainController)`; the complete535A3/5179C/535AF branch consumes no optional
register context or external source/resource services. It is never replaced
with an advertised standalone64 receiver. Conditional535F1/C2 and final key
reset call096's shared physical-note controller. Unsupported receiver branches
fail explicitly, with no successful skipped callback.

`program_rebuild::process` composes the existing541F6 request, this actual
snapshot when identity>=100000, and542FF/54342 completion in the same journal.
Its Context describes the hardware stack at entry541F6; the wrapper prepends
the actual54255 snapshot returnPC and obtains actual Y1/Y0 from the preceding
parameter allocation. Low-level request/finish remain available with an
explicit required snapshot continuation; `process` closes that continuation.
Higher identities are required even after explicit Single-mode readback, as
shown by the separate maintained Single observer.

`canonical_startup::Owner::initializeParts` now calls this same helper for all
16 real cold descriptors. The overload accepting a concrete receiver can
service actual pending rows; its cold convenience overload fails if a pending
row requires an unavailable receiver. No duplicate cold snapshot port remains.
The authenticated562A7/562A8 X/Y0 stores are represented before the part loop,
including the real flattened template Y address.

Independent original-MMU checks compare all canonical physical words
and returnedR1. Snapshot64 contexts/150,994,624 exact checks pass in O2
and UBSan with the final093 receiver and concrete sustain continuation.
Synchronous rebuild128 contexts/301,989,248 checks and startup25,952,085
checks previously passed O2/UBSan before the widened sustain dependency
cohort. **The final integrated rebuild replay is pending an owned096 fix.** Snapshot contexts exercise empty and active pending rows across
all16 row positions, actual CB4 source163 and sustain64, global/hold gates,
mode51607 physical sustain, arp key releases, both physical cleanup branches,
real allocation/copy ownership and retained part replacement. Rebuild contexts
cover both identity classes, unchanged-owner escapes and old-state demotion.
Receiver internals have separate093/096 qualifications; this cohort does not
claim every receiver/part-state Cartesian combination or normal audio parity.

Native contracts prove missing-word, unavailable-receiver, allocation and
capacity rollback, preserved canonical bank ownership, actual stack stores,
zero processing allocations and invalid-context rejection. Startup's existing
native ownership/copy/move/warm-reload contracts also pass. The original cold
16-part oracle still uses the documented explicit actual DO-stack contexts:
the original interpreter's recursive DO transport loses the outer loop when
52044 saves SSH; invalid full-entry JIT attempts remain failed references.

Private recipes/provenance and final scalar receipts are under
`private/ti2-completion-100/agent095/`. Every checker uses DSP Lab
`audio_workspace`, records source/resource/library hashes, requires genuine
MMU and no emulator faults, and removes its binary, seed and temporary assets.
Owned disassembly scratch was removed after preserving hashes, decoded ranges,
replay recipe and durable findings in `disassembly-cleanup.json`.

## Preserved integrated failure and dependency gate

The widened final rebuild O2 cohort failed at scenario115, X680DA
(old part68040+9A): native7, original6. This has actual pending source64
with target0, arp mode51601,13 retained keys and an odd low-bit end word.
096 independently reproduced and confirmed that original P517B9 visits the
end word for a nonempty retained list; its earlier markReleased loop used
`at<end`. The corrected096 loop must handle the empty list separately and
visit `at<=end` for nonempty lists.095 does not edit or silently compensate
for that owned dependency. The actual failing original receipt is retained
as `snapshot-rebuild-final-dependencies-o2.json`.

This export contains the complete concrete snapshot/startup/rebuild change
and its full replay recipes, with the integrated final gate explicitly open.
Root must install096's independently qualified corrected arpeggiator/note
headers, then run `check_part_snapshot.py`,
`check_program_snapshot_rebuild.py` and `check_canonical_startup.py`, each
with and without `--ubsan`, using fresh receipt paths. Preserve the failed
receipt; no cohort, row, callback or original check is skipped. Exact frozen
dependency hashes and all export pre/post hashes accompany the patch.
