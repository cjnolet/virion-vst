# Canonical shared noise feedback and white-source processing

`ti2_shared_noise_owner.hpp` owns actual X4C000..4C1FF and Y46AC3, initialized
from an explicit complete original snapshot. It introduces no native RNG, seed,
clock or fabricated initialization. The phase-cache transaction consumes these
same cells through the previously qualified P4FE7E law; cache hits retain the
noise state. LFO source contexts publish the actual current X4C000 word without
advancing it. These are explicit adapters, not automatic streaming ownership.

The new component implements P4FE94's exact64-cell clear, P4FE49..57's feedback
core with distinct in-place/external destination ordering, and P4FDF2's actual
white-color source-mixing branch. The final feedback store remains visible when
it aliases the generated source buffer. Original ADD/ROL/store order and raw
A1 transfers are retained. Zero noise amount preserves the actual state and
source vector. All updates validate their bounds before publication, with no
rendering allocation. Larger64/128/256/512-word graph spans are explicit inputs;
the component never infers the real dispatch epoch from a host callback.

`research/check_shared_noise_owner.py` passes O2 and UBSan original-instruction
comparisons:32,768 persistent mixed visits per run,21,527,744 exact state/source/
publication words, zero error. Both runs use genuine original MMU mappings with
no stderr diagnostics. Native tests additionally cover canonical phase-cache
admission/hits, actual LFO publication, uninitialized/late-invalid-input rollback,
zero-amount null behavior and1,024 mixed allocation-tracked histories with zero
allocations. The [receipt](../../validation/ti2-completion-100-shared-noise.json)
retains source hashes and separate scopes.

Colored filtering after the feedback core, full noise-source initialization/
transport, internal-noise FM and automatic source/renderer integration remain
required. This component does not substitute white noise for another selected
color or claim full preset fidelity, two-DSP streaming or MPC performance.
The initial checker signedness build failure remains private; all temporary
seeds, binaries and disassembly images were removed after their cases. The
private static-recovery recipe remains reproducible from the unchanged firmware.
