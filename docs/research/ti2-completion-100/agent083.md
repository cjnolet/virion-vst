# Investigator083: cached WavePWM source model3

Implemented `ti2_wavepwm_word_source.hpp` from the literal model3 table entry
567CD →56814 and template56819. This component uses the same authenticated
cached wave resources and original selector/sample helpers as model2. It adds
no approximate oscillator, synthesized cache entry or missing-tail default.

The fixed template runs spread lookup, rounded pitch detune, pitch increment,
sharpness, primary phase/FM, retained detune drift, wrapped width, shortest-path
phase shift, one wave selection, two sample passes, subtraction and attenuation.
The thirteen typed constructor records preserve all argument order and original
sentinels. Their addresses are supplied by the actual compiler; this helper
does not invent allocation results or continuation addresses.

## Ownership and explicit inputs

`Graph::construct(3)` performs a genuine new-graph reset. `State` retains primary
phase/FM history, the original drift initialization word and phase, phase-shift
history and both gain histories. Changes between visits preserve these owners.
`restore` rejects malformed words without changing the retained graph.

`Visit` uses signed24 original working controls, an even power-of-two vector
from2 through512, actual Y43/Y17/Y59219/Y545FD, actual X5CCAA/X54146/X1F09/X1F0D,
an actual decoded-cache base, both sample nodes' two actual prefetch tail words,
and explicit final-gain in-place geometry. X5CCAA=32768 and Y17=7FFFFF are the
qualified literal prerequisite values; missing prerequisites fail explicitly.
No host-rate conversion, phase-tail zeros or coefficient constants are inferred.

The shared phase/FM scratch, Y35–3B and X:E/F/Y:F use model2's qualified
`sampleVector` helper. Y34 remains in canonical primary-control Scratch and Y:E
remains in canonical primary Globals. The caller supplies the shared random pair
and cache-header flags; publication occurs only after the whole visit succeeds.
This does not create an independent authoritative RNG/cache/scratch owner.

Processing allocates nothing, performs no I/O, adds no buffering latency and
commits only the active output prefix. The logical typed vectors support full
caller input/output aliasing. Internal compiler liveness, arbitrary partially
overlapping compiled buffers/records and automatic address publication remain
separate compiler integration boundaries; this adapter does not infer them.
The final dry-gain shortcut requires the explicit actual in-place witness.

## Shared-node compatibility

The original source invokes the same P5AFF2/P5AF5F gain arithmetic used by
Character. A separate focused compatibility delta expands only `GainVector`'s
admitted geometry to512 frames/shift9; arithmetic and the existing Character
renderer limits remain unchanged. Existing Character graph, runtime, Widener
and Cabinet suites pass O2 and UBSan. The common sampler compatibility delta
belongs to investigator082 and is not duplicated in this patch.

## Qualification

Both O2 and O1+UBSan pass **6,700,400 exact comparisons per generated and
recorded-Y43 cohort**. Each cohort includes9,600 retained graph visits over all
100 user-provided decoded waves, frames2–512, FM branches, cold/retained RNG,
changing width/detune/gains, both final-gain alias choices,600 actual unity-gain
bypasses and204,800 original constructor words. Audio and intermediate vectors
contribute6,207,600 comparisons. Original instruction execution uses genuine
MMU mappings; shared diagnostics report no faults. The recorded cohort substitutes
16 measured Y43 words from44.1/48k captures; the other graph state is generated,
so these are not complete live source snapshots.

Native synthetic and authenticated-resource modes pass copy/reset/retry,
late decoded-address failure atomicity, untouched output tails, explicit
in-place prerequisites, two sequential canonical RNG draws versus null draws,
branch-specific prefetch scratch negative controls and512 allocation-tracked
retained visits per mode/build.

The initial build caught C++ hexadecimal-token whitespace. An initial scratch
negative control assumed all sampler branches store Y3A/B; the authentic wave
selected the plain branch that instead stores X:E/F and Y:E/F. The corrected
assertions follow the actual selected branch, with an independent blended
synthetic case that discriminates missing tail inputs. No DSP mismatch was
hidden or tolerance changed. Scalar failure records and commands are retained
privately; generated disassemblies, seeds, binaries and workspaces are removed.

This is development qualification against the explicit local dev7 divider
headers. The published immutable divider pin is still pending. Automatic cache
service/compiler/allocation, the outer quality/Unison scheduler and ordinary
MIDI-to-complete-renderer admission remain open. This component does not establish
complete preset playback, hardware performance or whole-instrument TI2 parity.
