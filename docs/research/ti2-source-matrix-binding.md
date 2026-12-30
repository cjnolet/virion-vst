# Native TI2 source/matrix binding

The canonical source initializer previously defaulted to
`RejectMatrixInitialization`. An enabled C79 matrix therefore needed a separately
supplied implementation. The default now is the recovered native
`canonical_control::DynamicMatrixOwner`, and the rejecting placeholder is removed.

`VoiceOwner::initialize` binds original resources, metadata and source descriptors.
`Engine::configureFreshTI2CanonicalControls` binds that source processor alongside
control ingress when supplied matrix resources. The new
`Engine::initializeTI2CanonicalSource` entry executes the actual P564CB/P56119
composition through the bound native owner, with the caller's original identities,
register context and provisional word journal.

Setup failure preserves the prior binding. Copies require rebinding; moves
transfer the executing owner and clear the original. Prepare clears both source
and control bindings. Processing is allocation-free. Missing resources and invalid
state produce an error without selecting an approximate modulation processor.

Optimized and UBSan original-instruction checks each pass:

| Cohort | Scenarios | Exact memory/register checks |
| --- | ---: | ---: |
| Source initialization, matrix disabled | 4,096 | 6,644,839 |
| Enabled/null C79 with Panorama targets | 4,096 | 6,648,935 |
| Fourteen controller/LFO/Panorama targets | 4,096 | 6,649,753 |

The fourteen-target cohort explicitly authors current custom-selector0, including
cases that change the LFO type. It is a controlled valid-input cohort. The older
random-selector trial faults the original reference and rejects native case119;
that failed trial and its replay remain retained separately. No original fault
was accepted as passing evidence or used to tune the native DSP.

Native integration checks additionally cover a real constant-source-to-Panorama
route, identical provisional journals through the direct and Engine APIs,
copy/move ownership, failed setup, missing-word rollback, rate rejection and zero
allocations. Final combined native/adapter outcomes and source hashes are in the
[validation receipt](../validation/ti2-no-fallback-removal.json).

The final bound implementation passes the complete native `make test` gate and
four SDK adapter suites: plugin state, legacy parameter order, performance matrix
and controller lifecycle. Source hashes remain stable and all temporary builds,
resource fixtures and renders are removed. These adapter checks are separate
from a release-package SDK host or physical-device qualification.

This completes the default implementation and Engine binding at this explicit
canonical source/matrix endpoint. The complete ordinary MIDI-to-output renderer,
remaining engine-wide fallbacks, full-preset sound equivalence and hardware
qualification remain separate work. Changes are isolated in
`virion-ti2-no-fallbacks`; the existing recovery checkout is being edited
independently and was not overwritten.
