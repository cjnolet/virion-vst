# Native TI2 cached-source and primary-vector pipeline

`Engine::renderTI2CanonicalPrimarySource` now executes the recovered cached-source
replay, envelope/LFO/matrix producer, primary frontend and primary source vector
in one canonical-memory transaction. Its output includes actual source samples
at Y:C00 and source histories, rather than stopping at a prepared oscillator
visit. This remains a canonical Engine endpoint; ordinary `Engine::render` has
not been switched to it.

## Cached-source replay

`ti2_canonical_source_cache.hpp` implements the C4E entry before P5648D. When
Y(part+B2) is nonzero, it restores seven current expanded words at X(expanded+2B)
through X(expanded+31) into Y7..YD, then executes the C7D dynamic matrix entry.
That entry bypasses the later C79 X(part+B2) gate. The native matrix service has
an explicit `restoredDynamic` scope for this distinction; existing `complete`
and `dynamicOnly` callers preserve their previous gates and arithmetic.

C4E does not advance envelopes or LFOs and does not execute the separate P37B
assigned-LFO tail. Its zero gate preserves the current source words. A selected
unsupported receiver, missing input or capacity failure preserves both the
incoming journal and result. Every callback reads the provisional canonical
epoch, including restored words and earlier callback changes.

`Engine::serviceTI2CanonicalSourceCache` borrows the existing authenticated
receiver/matrix binding. `prepareTI2CanonicalPrimarySource` now starts with this
replay before control production and frontend preparation. Its returned `cache`
field records whether replay ran. A failure in any later stage also rolls back
the replay and its receiver publications.

## Source-word execution

`canonical_primary::processWords` exposes the existing native P430 kernel's
canonical-memory outputs without requiring firmware volatile registers. Its
`WordContext` supplies the actual AGU modifiers and alternate-output N6. The
physical identity is read from current X2; P430's C00 cursor and N0=17 are literal
entry setup. Internal arithmetic locals are overwritten by the semantic kernel
before they affect memory. This is qualified against the existing full-register
API by comparing its entire ordered store sequence, including intermediate
stores. The register-returning API remains available and unchanged.

The Engine method composes preparation with this source-word call and publishes
only when both succeed. It uses the executing input's modifiers/N6 and requires
the admitted actual addressing context: M0..M5 linear FFFFFF, source M6 equal to
the source span minus one, and the existing source geometry/code-epoch limits.
Invoke this composition at the original first-source entry with R6=C00; it is
not an arbitrary later-partition or graph-dispatch API.
Caller-supplied XY reads provide live tables, wave samples, noise, histories and
descriptors. A separate `ReadCode(address)` supplies current P template words.
These are data inputs to native C++ processing; production executes no firmware
instructions. The interface returns canonical RAM and source-vector metrics,
not firmware volatile registers, flags, a full P-code epoch or a float audio bus.

No second resource bank is added to Engine. The existing canonical setup and
48 kHz lifecycle guard applies. Copies need rebinding; rate changes invalidate
the binding. All processing calls allocate zero heap memory and reject absent
inputs. The existing 8,192-store transaction capacity remains explicit.

## Shared-noise scratch correction

The joined checker exposed three real P4FE33 publications omitted by the prior
frontend bridge: full frames at X:F, pair count at Y:F, and the saved caller
half-frame geometry at X:E. The frontend now stages those words alongside the
shared noise cells, expanded histories and restored Y4856E. Earlier component
cohorts did not track all three cells; the broader retained-bank check does.

## Reference qualification

Firmware SHA-256:
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.

The cached-source checker uses seed 100014 and genuine MMU mapping. It has two
separate modes: C4E alone/with P5648D, and the complete Engine source pipeline
against original C4E -> P5648D -> P72F/P430 calls. Both retain independent native
RAM from the ordered loader/fixture stores and subsequent native journals.
P templates are independently seeded too. No post-visit reference memory or
registers feed the native candidate. Explicit fresh-allocation zeroes belong to
this authored fixture, never to production read policy.

The full pipeline uses two external part identities supported by the existing
Engine setup, all 55 physical identities, four retained 512-word source visits
per scene, eight control shifts, seven LFO shapes, clocked/unclocked/follower
contexts, fourteen matrix destinations, four coupling selectors, ring modes,
four noise colors and current primary waveform descriptors. Selected FM modes
can have zero amount in this cohort; the separate frontend/source cohorts cover
nonzero amounts. Input SR is zero. Repeated visits exercise the source phase;
filter/audio/FX passes between graphs are outside this cohort.

The cache-only/control mode additionally includes internal part identities.
An initial attempt to bind the full Engine cohort to an internal part was
rejected by the existing setup's external-part requirement. That limitation is
retained, rather than broadening the setup without qualification. The separate
ordinary/alternate/split source oracle and the frontend/source join remain
distinct compatibility cohorts.

Final optimized and UBSan runs each passed with maximum error zero:

| Cohort | Visits | Exact checks |
| --- | ---: | ---: |
| Engine cache/control/frontend/source pipeline | 4,096 | 29,530,042 |
| Cache replay alone/with control producer | 3,456 | 22,394,312 |
| Frontend joined with canonical source vector | 4,096 | 5,476,706 |
| Ordinary/alternate/split source and ordered word-interface stores | 2,048 | 8,530,231 |

The full Engine cohort produced 2,097,151 nonzero words out of 2,097,152 source
samples in each build. The source-only live-resource positive controls changed
output in 470 atlas interventions and 583 pitch-table interventions. These are
authored word-level comparisons, not full-preset audio or hardware qualification.

The final `make -j6 all test` gate passed with 206 compiler invocations and stable
source hashes, including existing Engine audio/lifecycle/allocation, canonical
DSP, import/preset, CLI and extraction checks. All reference receipts confirm
stable source hashes, clean diagnostics and removal of their DSP Lab workspaces.
The native gate also confirms removal of its owned build symlink and workspace.

The same-platform default-render probe against `c1f25b3` remained byte-identical:
15,360,480 bytes across five sample rates, four host block sizes, both procedural
FX modes, control edits, release and panic. This confirms compatibility of the
ordinary renderer; it is not a TI2 audio-parity measurement.

Reproduce using the pinned DSP Lab environment:

```sh
python research/check_canonical_source_cache.py --primary \
  --firmware /path/to/local/TI2.bin \
  --original-source /path/to/local/gearmulator \
  --original-build /path/to/local/reference-build \
  --output /path/to/fresh/private-receipt.json
```

Omit `--primary` for cache replay alone/with controls. Repeat both modes with
`--ubsan` and fresh receipts. The other recipes are
`research/check_canonical_primary_frontend.py` and
`research/check_canonical_primary_source.py`, with the same resource arguments.
Native tests cover the C7D gate, exclusion of the assigned-LFO tail, pending-word
forwarding, exact retries, late failures, capacity, Engine binding and allocation.
They also check rollback across the complete Engine source transaction when a
late P template read fails.

Private receipts retain source/input/binary hashes, dependency identity, commands,
diagnostics and cleanup. Failed fixtures are retained separately: missing R1/R4
caller context, confusion between intermediate journal stores and final memory,
internal Engine setup rejection, and a checker P/Y space mix-up. None was fixed
by adjusting processing gain, fitting output or relaxing a comparison threshold.
The missing noise scratch stores were a processing defect and are fixed in code.
DSP Lab workspaces remove seeds and compiler products; static inspection retains
hashes/ranges and findings while raw disassembly is removed.

## Remaining fallback removal

Normal MIDI-to-output playback still needs canonical startup/program construction,
note allocation, the actual graph caller around this source phase, quality and
Unison scheduling, connected filter/output passes, retained graph lifetime and
MAIN effects integration. Frontend P-code patches are not outputs of its data
API; the executing native coordinator must own consistent source/code epochs.
Advanced models and unsupported tuning/addressing contexts continue to reject
at the explicit canonical endpoint. The ordinary renderer still has approximate
paths, so this checkpoint is not a fallback-free engine or full-preset parity.
