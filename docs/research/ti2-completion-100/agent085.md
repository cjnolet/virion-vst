# Investigator085: original source binding compiler

This implementation recovers the actual source-selection, template-port binding
and nested finalization stages. It does not claim the complete source compiler,
wave-cache producer or normal renderer is finished.

`ti2_source_binding_resources.hpp` authenticates the original source-table epoch
for models0–7. The private resource contains each selected wrapper and its
thirteen symbolic ports. `dispatchSource` consumes the literal57DFB argument
triple (selector cell, activity cell, source table), selects the original
wrapper, and calls `beginSource` to reproduce57DA5. Values below0x10000 are used
directly, then clamped to7. Values at or above0x10000 first use their high16.
An inactive activity cell selects the original model0 branch, including when
the unused stored selector is negative. An active negative coordinate has no
qualified source-table element and returns an explicit failure.

`ti2_source_bindings.hpp` reproduces57DA5's physical frame layout, consumed
caller arguments, skipped low19==0 alias ports, actual X57DA3 stack pointer,
and57DC4/57DED's ordered record relocation. Negative stored words are matched
against the actual binding keys. If the matched argument is an A0/A8 symbolic
reference, the referring tag and offset remain; other argument classes replace
the complete word. Reads forward every staged store, including mapping-table
and argument overlaps. Nested frames finish in the actual inner-to-outer order.

Positive immediates are untouched by57DC4, including literal1F03. The reference
gate explicitly checks that value after each actual model wrapper/finalizer.
This establishes this pass's behavior; it does not replace the separate proof
of54C07 descriptor dispatch, liveness passes54C2A/54C72, physical buffer
allocation or a complete compiled source graph. Existing Grain/Formant APIs
must keep their explicit compiled fill argument until their complete producer
chain is joined.

The production API borrows caller-provided canonical X read/writable callbacks
and DSP Lab's published fixed journal. It stages changes without mutating RAM,
allocating, performing I/O or inferring a temporary address. Callers publish the
journal in order only after the enclosing constructor transaction succeeds.
Every operation leaves registers and the existing journal unchanged on failure.
Resources are setup-only and firmware-derived bytes remain private.

Supported instruction-domain bounds are64 binding arguments,4096 record words
per frame and8192 ordered journal entries. Actual bootstrap Y16 must be supplied
as1. Address arithmetic must not wrap the24-bit address space. A missing memory
cell, unknown template/resource epoch, invalid frame, unsupported active table
coordinate or exhausted journal produces an explicit failure; it never admits a
different oscillator or invents an allocation. Setup and the outer compiler
must choose and retain actual RAM/directory/DMA ownership.

The maintained original oracle includes4096 generic binding cases,2048 nested
two-frame cases,1024 cases where records overlap their binding frame,4096 actual
model0–7 wrapper/finalizer cases, and4096 actual source-selector dispatches.
Each build compares135,029,484 memory/register words over15360 scenarios, with
zero differences. It includes bare alias/null ports, duplicate bindings, all
symbolic tag classes, literal positive immediates, cursor restoration and
shared-memory store order. Native synthetic and private-resource tests check
resource rejection, copies, failure atomicity and zero allocations.

Two failed development hypotheses are retained in the private findings: the
existing heap-only adapter cannot represent X57DA3, so the compiler now uses
explicit canonical callbacks; the first dispatcher extension incorrectly
always took high16, and the actual raw1 positive control rejected it. The latter
was corrected to the original short-immediate threshold0x10000. Neither failed
candidate was promoted.

Replay:

```sh
python research/check_source_bindings.py \
  --firmware /path/to/Access\ Virus\ TI.bin \
  --original-source /path/to/gearmulator \
  --original-build /path/to/reference/build \
  --output /path/to/fresh/source-bindings.json
```

Repeat with `--ubsan` for the sanitized cohort. Use the consumer's immutable
published DSP Lab pin. No new shared dependency is needed for this component.
These are instruction/component checks, not full-preset audio comparisons,
complete compiler/cache integration, ARM/device performance or normal playback
qualification. The source selector's actual table epoch, complete descriptor
construction and subsequent source/quality/Unison owners remain explicit.
