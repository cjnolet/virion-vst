# Agent044 — original primary oscillator word ingress

Actual investigator `/root/agent044_primary_word_ingress`, exclusive slot-a,
staged baseline `97386d93566ce666bc6bb40148f60c2d7196f99f`. Seven new owned
files only; no Engine, Patch, existing header, wrapper or build-file edits.
Single internal synthesis; Multi and external audio remain excluded.

`ti2_primary_word_ingress.hpp` produces actual signed24 Y:C00 primary source
vectors through the original P88C source-mix dispatch, P430 count/callback
handling, fresh P4F88A coefficient initialization, P4F7FF silence gate and
P4F84D vector generation. This is a callable source component before OSC3,
noise, filters and gain, not complete automatic MIDI-to-original audio.

## State and ownership

`Resources::bind` borrows validated immutable `OscillatorTables` and the actual
six-word Y469DA..DF pitch descriptor. Bind outside rendering, retain the table
lifetime and bind a new resource epoch after table changes. No native phase,
invented seed, fitted gain or captured-output playback supplies the waveform.

`process` consumes literal physical offsets15..25, shared X/Y:B1C..B27 cache,
Y46A45..60 globals and the original Y55FD9/Y55FDA graph count/exponent. Supported
complete source spans are64/128/256/512, with R6=C00, first callback559, second
metadata callback564/584, coupled flag Y46A52=0 and ordinary quality. A complete
source clock is never partitioned into host callbacks. Fresh flag Y46A4F clears,
mirrors the original targets and executes both coefficient initializers before
gate/arming. `firstDeferredArmed` retains original P4F864 JSR5C2/NOP state.

The maintained `SingleSpectralLoop` and `ClassicSpectralLoop` semantic kernels
remain unchanged. This component selects the three actual P88C residual
instruction profiles from literal Y(R4+$D): negative P62E/P66A ADD, zero
P63F/P66B MAC(-residue,phase), positive P650/P66C/P67F ABS+MAC. Wide integer
corrections preserve the original accumulator before transfer.

`ti2_primary_word_source.hpp::processSource` binds the canonical agent042
`Voice`: agent041 quality physical cells, agent042 physical cells and agent043
expanded state. Eighteen previously unowned source cells live in `Additional`,
whose constructor requires an explicit actual snapshot. Expanded words are not
misread as part-target cells. Original quality globals Y46A5A..5E must match the
source globals on entry, and actual source-count updates are published back.
All processing allocates nothing and rejects atomically, preserving output and
all canonical state. Caller serializes access and retains borrowed lifetimes.

## Qualification and retained failures

The final frozen-source run passed **16,384 complete persistent warm/fresh
vectors**, **6,422,528 output/physical/cache/global word comparisons**, maximum
error0, all64 original classic descriptor IDs, four graph spans and all three
source-mix profiles. It includes2,048 null-gated vectors and162,003 native
waveform crossings; the crossing count is not an independently measured original
instruction-retirement counter. Original execution uses unmodified DO and the
original P88C dispatcher, with one genuine MMU mapping and no stderr/fault.
Inputs are authored literal state with actual firmware resources, not complete
preset boot snapshots or replayed audio.

Native O2 warnings-as-errors/pedantic and UBSan pass meaningful nonzero/fresh
canonical-reference equivalence, unrelated-state preservation, atomic invalid
input, source-count/quality synchronization and zero-allocation checks. DSP Lab
is pinned to published revision `69f0dfbd2f60086074c1f6837e28a5ae7e06eb76`.
Private `final-qualified.json` records source stability, installed distribution
provenance, library/dependency/source/binary hashes and verified scratch cleanup.

The first adapter matched its first vector but diverged on the next vector at
sample36 (native4170867, original5848266). The cause was missing original
source-mix instruction selection, not a demonstrated historical kernel defect.
The retained reconstruction patch reproduces that earlier failing adapter.
Early diagnostic stepping was invalid because `execInterpreter()` executes an
entire DO loop internally; diagnostic DO replacement also required `memWriteP`
to invalidate the opcode cache. These diagnostics do not qualify the final
implementation. One passing attempt is explicitly invalid for frozen-source
qualification because source changed during orchestration. All failure and
superseded receipts remain private alongside the final receipt.

Reproduce using the pinned interpreter:

```sh
python research/check_primary_word_ingress.py \
  --firmware '<local Access Virus TI.bin>' \
  --original-source '<local gearmulator>' \
  --original-build '<local reference build>' \
  --output '<fresh private receipt.json>'
```

DSP Lab owns disposable resource, compiler and executable workspaces; all were
removed after the run. Private receipts/reconstruction remain in campaign
`private/ti2-completion-100/agent044/`. No firmware, extracted sample resources,
generated audio or reference captures are included in this patch.

## Remaining integration

The full P72F raw/live-control frontend and P566C6 source graph preparation/gates
remain separate, as do source2 coupling, FM/sync, alternate quality, first-source
saw/pulse callback54A, advanced oscillator models, OSC3 P4F946 and shared noise
P4FDF2. Excitation P905 is agent042's separate component. Scheduler, renderer,
wrapper, host and hardware integration remain required. No full two-DSP
boot/audio,512-control readback, MPC/ARM, CPU or hardware qualification is
claimed. No commit, push, installation or device action is included.
