# Agent096 shared physical-note control owner

`ti2_physical_note_control.hpp` owns actual P535AF pedal state/scanning,
P535F1 mode-off cleanup, P535F5 physical release, P535C2 hold scanning,
P536F1 retained/arp key reset and P5332B shared key-history clear. It uses
actual original part R1/R4, physical identities and X49236 scan count.
It does not replace any branch with a native panic, note bitset or voice age.

API: `physical_note_control::process(Operation, Registers, Read, Journal&,
Word control=0) -> Status`. Registers are `{part,partY,pitch,velocity}` with
actual raw signed24 Y1/Y0. Read is `(wave_cache::Space,unsigned) ->
optional<int32_t>`; Journal is the existing canonical8192 fixed write journal.
The control argument is original A1 only for P535AF. Other operations do not
consume incoming A1, R5, N5, M0 or M6. Every operation preserves actual
R1/R4/Y1/Y0; P535C2 performs the original X/Y3 save and restore. Accumulator
and other scratch-register values are not promised by this word-owner API.

All stores remain provisional. Reads forward prior journal stores; actual
stores may define their destination. Missing reads, invalid physical scan
counts and capacity failures preserve the incoming journal. There is no
retained callback, memory pointer, resource-manager state or allocation.

The independent genuine-MMU original checker passes2,844,672 exact word and
preserved-register checks across6,144 scenarios in O2 and UBSan builds. This
covers both original part address classes, all encoded physical states,
matching/detached part rows, positive/zero/negative pedal words, retained hold,
key reset and actual high-water scan lengths. Native canonical-memory tests
verify staged publication, failure rollback and zero processing allocations.
No firmware endpoint is cut in this cohort. This establishes these control
owners, not full program construction, source initialization or audio parity.

Private provenance/replay receipts are under
`private/ti2-completion-100/agent096/physical-control-final-*.json`.
DSP Lab workspaces remove binaries and private firmware seeds after each run.
