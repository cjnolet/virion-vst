# Native output and wait epochs

`ti2_canonical_output_frame.hpp` implements P552AF using the actual descriptor
callbacks, retained buffers and addressing. The pipelined probe's original
limited transfers select the nonlinear or interleaved doubling path. Full-scale
parallel accumulator moves retain their original limited24 behavior. There is
no substitute output shaper or buffer for missing canonical memory.

The sanitized comparison through `Engine::processTI2CanonicalOutputFrame`
passes 360 scenarios, 540 active descriptors and 377,500,536 exact checks with
zero differences. It covers all three original descriptor callbacks, both
paths, signed full-scale/threshold inputs and circular addressing. Full physical
P/X/Y, every R/N/M/data/accumulator field and caller/loop returns are checked.

The initial external-PC branch counters were invalid: this interpreter executes
whole DO bodies inside `do_start`. The corrected comparison retains every
uncut memory/register check and uses final architectural N6 to independently
identify the original branch in 108 single-active-descriptor epochs. Earlier
failed observation and transfer-recurrence receipts are retained privately.
No numerical threshold or memory comparison was relaxed.

`ti2_canonical_wait_epoch.hpp` composes P55257/P55259/P55253, including the
original output visit, ring meter, P5200A low/high edge polling, P52011 literal
return, descriptor retirement and P55284 reader advancement. Its staged
`Engine::stepTI2CanonicalWaitEpoch` interface consumes one actual peripheral
observation per poll. Waiting stays explicit until the supplied edge occurs.
No producer movement, completed IRQ, clock or successful poll is generated.
`complete53840` denotes the original JMP into the next main-loop epoch.

The sanitized wait comparison passes 96 declared CPU-flow scenarios, 768
published boundaries, 256 peripheral samples and 805,332,480 exact checks with
zero differences. **Its ESAI samples and retained-peak interventions are
controlled fixture inputs.** This does not qualify a genuine SSI clock, IRQ
owner, live epoch, or ordinary Engine streaming activation.

Native contracts cover both output paths, full-scale transfer, inactive rows,
late missing words, capacity rollback, real descriptor admission, repeated
pending polls, both edge directions and wrapped reader advancement without
processing allocations. Both tests are included in `ti2-completion-test`.

Run `research/check_canonical_program_supervisor.py` with `--output-frame` or
`--wait-epoch` and the firmware/interpreter arguments described in
[the builder budget contract](ti2-native-builder-budget.md). See the
[output receipt](../validation/ti2-native-output-frame.json) and
[wait receipt](../validation/ti2-native-wait-epoch.json). The ordinary event,
voice and hardware-clock owners and frontend mapping gate remain incomplete.
