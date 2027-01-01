# Native MIDI controller frontends

`ti2_canonical_midi_controls.hpp` implements P519BA controller, P519CE alternate
controller bank, P519D6 pressure and P519D9 bend, followed by the actual native
51A10/CB4 ingress. It reads the six-entry whitelist, bank gates, descriptor words
and program-code eligibility from current memory, including pending writes.
Bend uses the original raw56 arithmetic and limited transfers: its valid byte
endpoints produce -800000, neutral0 and maximum7FFC00. Suppressed alternate
messages do not inspect their descriptor or code.

`process(Entry, Registers&, Read, ProgramRead, Writes&, ReturnStack*, optional LA)`
is allocation-free and atomic for registers and journal. Missing memory/code,
invalid state/context, unsupported addressing/receiver or capacity failure leaves
both unchanged. The caller supplies authentic registers and optional SSH/LA
context; this API generates no clocks, host events or invented callback data.

The maintained checker `research/check_canonical_midi_controls.py` compares
independent native and original physical RAM plus every represented register for
676 scenes and2,028 retained visits. It covers both banks, live whitelist,
pressure/bend arithmetic,36 bend byte combinations, pending smoothing queues,
linear/multiple-mask modifiers and real store/Saturation/Hold receivers. Actual
original PCs must visit Saturation174 and Hold96 times. Both optimized and
sanitized runs pass2,126,566,884 exact checks with zero error. Native contracts
add missing-word/code/capacity/context rollback and zero-allocation checks.

The initial synthetic fixture overwrote bootstrap callback words before stock
scenes; its stock-receiver claim was invalid. The corrected fixture verifies
bootstrap callbacks, restores the actual callback each scene and requires the
positive PC counts. The native algorithm was unchanged. Failure/correction and
promotion deltas remain private. No scene, tolerance or threshold was discarded.
See the [scalar receipt](../validation/ti2-native-midi-controls.json).

This completes these callable frontends, not the complete parser, all receivers
or ordinary canonical MIDI-to-audio streaming. Private firmware and reference
resources remain uncommitted; disposable builds and superseded prototypes were
removed. Whole-preset parity, wrapper/hardware and timing claims remain open.
