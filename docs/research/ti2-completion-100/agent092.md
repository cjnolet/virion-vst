# Investigator092: live Single controls and retained-owner Smooth

The live producer now owns receiver ingress and service transactions rather
than retaining caller-provided source/effect control snapshots.
`ti2_live_controls.hpp` binds every supported ordinal to the maintained
canonical receiver bank. Its synchronous reader accepts
`(wave_cache::Space,unsigned address)->optional<int32_t>`; its journal is DSP
Lab's fixed8192-entry signed24 write journal, using the same low-X/Y and shared
external keys as investigator091's compiled source adapter. A failed receiver,
missing word, invalid input or exhausted journal discards both queue changes and
all pending stores. Processing allocates nothing and retains no bank reader.

Byte edits, unexpanded Q16 automation and native plain-value edits are separate
entrypoints.55 existing stable MPC IDs have exact raw-byte or integer byte-64
inverses, checked against the importer across6060 values. No Hz, dB or envelope
time inverse is guessed. A source selector below65536 remains its original
direct index. The original512 wire bytes remain unchanged; the canonical v12
working carrier records explicit byte edits. Fractional automation and MIDI
performance updates do not quantize or rewrite either carrier. Importing or
storing a Single buffer alone does not invoke the DSP's working receiver.

Each live callback reads actual part context from the canonical bank, with
earlier writes forwarded. A receiver declaring `requiresExpanded=false` adds
no unrelated pre-note Y2/Expanded requirement; other consumers use actual Y2.
The incoming authored X47B51
value is staged before Smooth substitutes its older current word. Successful
transactions publish the actual part's mode/countdown, global sequence and all
sixteen seven-word records together with the receiver's canonical stores.
Primary, note, musical and working-copy replay services preserve their existing
recovered cadence and ownership. Silence and Off do not clear pending history.

The original ordinary loop P0C1E loads each record's owner, obtains its R4 and
reads that owner's Xpart+B1. `ordinaryTickOwned` therefore services retained
Single parts using their own canonical modes, rather than rebinding old records
to the current program. P51AB0 flushes only the selected owner for note/musical
events. `selectPart` preserves the shared16 records, sequence and service epoch,
and requires the newly allocated part's actual mode/countdown. P51ACD and
P51ADD have explicit owner and owner+descriptor retirement entrypoints; no
retirement is inferred from a native note-off. Existing fixed-owner APIs remain
available with their previous tests.

The separate narrow Engine delta adds production `CanonicalOwner` configure,
byte/Q16/native-ID/MIDI/service/replay/program-selection/retirement endpoints.
It preserves investigator091's compiler-source epoch hooks. Copying an Engine
does not fork its original control queue; panic invalidates the binding, while
fresh setup rejects held native voices. The concrete native test exercises an
actual canonical Noise Color receiver under Smooth and working replay, checks
the authored/current/global-record fields, MIDI carrier isolation, copy/reset
admission, explicit unsupported physical UI inputs and zero allocations.

`research/check_control_owned.py` uses the installed published DSP Lab4c2807e,
the specified firmware and actual OsTIrus interpreter/static libraries. Each O2
and O1+UBSan build checks21504 original states across3 retained owners and all21
modes, including fractional input, global/owner-gated service, owner-specific
note/music flush and both retirement services. The original must use genuine
MMU memory, produce no stderr/fault/fallback and have exact stored-word and
callback equality. This is an instruction/state qualification, not a complete
audio or normal-renderer qualification. The final receipt also runs eight
native groups and checks source stability and DSP Lab workspace cleanup.

The producer core is delivered independently of investigator093's expanding
canonical callback catalog. Its concrete Engine test used the catalog hashes
recorded in the private receipt; investigator093 owns that maintained header
and matrix changes, which are excluded from this patch. Remaining integration
requires the actual canonical bank/bootstrap owner to commit each successful
journal, run one global service epoch, connect wrapper edits/events, invoke
original compiler/rebuild/retirement owners at their recovered boundaries and
provide actual musical clock words. The normal native renderer and existing MPC
process loop do not automatically supply that schedule. Callback ordinals absent
from the catalog and nonlinear physical native UI inverses remain unsupported.
No fallback, guessed startup state or replacement source/effect algorithm was
introduced. Firmware, tables and original audio remain private; all disposable
builds, words, binaries and logs are removed by DSP Lab workspaces. Concise
failed-build and development/final receipts are retained privately.
