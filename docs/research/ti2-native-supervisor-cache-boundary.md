# Publish the supervisor before cache service

The public `canonical_program_supervisor::process` API now accepts an optional
`Boundary::beforeCache53859` for entry DE0. It runs the actual supervisor body,
then returns success with `Result::nextEntry == 0x53859` before the first cache
call. The caller can publish the real register/journal result and run the
existing staged cache service. This supplies a real scheduling boundary rather
than an invented successful cache callback.

The default remains `Boundary::complete`; its existing cache and graph
dependency contract is preserved. Unsupported boundary values or a pre-cache
boundary requested for another entry reject atomically. Missing inputs and
existing graph/receiver failures also preserve the caller's State, journal and
dependency state. No clock advance, peripheral completion or ordinary playback
activation is inferred from the returned boundary.

The reference checker now exercises this public atomic API directly for all
768 DE0 visits. Previously it instantiated the internal Machine, deliberately
ran into an unsupported cache call, and inspected provisional output. All
4,864 existing complete-register/physical-memory scenarios still match the
original CPU, including 512 cleanup visits and the existing work/activation/
retirement cases. The original stops at the real P53859 boundary, with actual
stack, loop and pending-interrupt checks. Comparisons remain exact.

The native contract checks successful empty-list publication, invalid-boundary
and late missing-input rollback, default complete-entry cache rejection, and
zero allocation. Its first extended attempt correctly exposed that the new
successful call changed registers used by a subsequent legacy assertion. The
fixture now restores its prior input before that independent sequence; native
processing and thresholds were unchanged. The private failure and correction
receipt remain retained. See the
[combined scalar receipt](../validation/ti2-native-runtime-owner-recovery.json)
and private supervisor receipts for commands and provenance; this is no
full-main-loop or audio claim.
