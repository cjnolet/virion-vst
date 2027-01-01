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

## Compiled-source control publication

The canonical P72F frontend now publishes the live P566C6 descriptor bank for
mixed and dual advanced source pairs. It uses the same descriptor producer as
the existing Wavetable, Grain, Formant and HyperSaw kernels. The preceding
shape and FM stages preserve the firmware's advanced-source gates. In
particular, an advanced source skips the Classic pulse-pitch correction, and
its paired ordinary source uses the original normalization. The firmware
retains the pre-gate FM word for the compiled path separately from its ordinary
FM input. The returned ordinary-source count is two, one, or zero. The compact
ordinary-only frontend keeps its rejection contract.

The ordinary-quality Engine P430 endpoint now also renders the ordinary
contribution of a mixed pair. P70C copies the operand load at P712 into
P430's ring slot, disabling ordinary Ring in this case. The copied instruction
does not call the OSC3 refresh. Mixed alternate quality and Split remain
outside this comparison. A fully advanced pair returns before P430 and uses
compiled graph nodes. Continuous scheduling of those nodes remains open.

`research/check_canonical_primary_frontend.py --advanced` exercises seven
nonzero selector words and both mixed source orders with changing live
controls. It compares original RAM at the P72F return for dual advanced pairs
and at both the P430 entry and return for mixed pairs. The mixed comparison
covers the ordinary part of the source output. Compiled nodes keep their own
reference checks. O2 and UBSan each pass 3,175,445 exact comparisons across
2,732 mixed vectors and 1,364 dual-advanced descriptor visits. The mixed
vectors contain 491,520 nonzero source words. The separate ordinary test
passes 5,476,706 exact comparisons across 4,096 continued P430 vectors with
two ordinary sources.

## Remaining fallback removal

| Source | Normal playback | Remaining integration |
| --- | --- | --- |
| Classic pair, Sync, FM and Sub | `oscillatorSample`, `oscillatorAt` and the normal source mixer still use portable waveform or control processing in some modes. | Publish live Classic pitch, phase, source geometry and code state through the recovered P430 owner. Connect the original mixer and qualify mixed Split and alternate-quality code states. |
| OSC3 and Slave | `oscillatorSlaveSample` and the ordinary OSC3 renderer still approximate the third-source path, including its shared waveform, pitch and phase history. | Reach P56421/P4F946 from normal note admission and retain the expanded voice owner through release and reuse. |
| HyperSaw | Active HyperSaw uses the native Curve, Sub Mix and applicable Cross-Sync resources. | Route live descriptor and controller words, random state, pitch and quality changes through the original compiled graph schedule. |
| Wavetable and Wave PWM | TI2 modes use the selected decoded identity and native word samplers. `originalWaveSample` still models startup with a 64-frame warm-up. | Use the current TI2 cache descriptors and actual loader, cache service, partial-table and retirement events. Connect compiled source controls and history. |
| Grain and Formant | `grainSample` uses the decoded table and the native grain window, with work-pitch and frame adaptation in the ordinary Engine. | Execute the selected model in `compiled_source` with the live compiler records, native clocks, buffers and histories. |

P565BA is the per-voice work graph. Its census and physical-binding stages
must run before the P543D0 transition copies the master records from X1F67 to
the live X1F88 work block. The retained work dispatcher now identifies source
invocations by their actual R3 cursor and relocated runtime PC. The compiler
manifest uses master coordinates, while gains, phase and history words are
read and written in the live copy. Pointer words already bound by the
compiler retain their values. The dispatcher follows the original gates and
mixers and binds the copied P563D6/P5641A nodes to their native voice stages.

The [retained-work comparison](ti2-native-compiled-work.md) exercises a
continuous Classic/Wavetable segment with original-generated controls and
the real next node. The separate 256-shape compiler inventory covers all 64
source pairs under four compiler-flag combinations. It identifies every
non-source work constructor but does not run audio for all those pairs.

Normal MIDI-to-output playback still needs a shared retained owner for startup,
program construction, note allocation, graph and code lifetime, quality and
Unison scheduling, and source-to-filter/output publication. The existing
canonical endpoints alone do not establish end-to-end source or patch parity.
