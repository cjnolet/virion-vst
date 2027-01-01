# Native distortion control coordinates

The six distortion editors use the original integer 0–127 coordinates in
MPC, and desktop Drive/Mix use those same coordinates. Published parameter
IDs and compact MPC aliases stay in place. Existing automation expressed in
physical units requires remapping.

| Control | Original ordinal |
| --- | ---: |
| Drive | 229 |
| Mix | 328 |
| Treble | 326 |
| High Cut | 327 |
| Tone | 330 |
| Quality | 329 |
| Selector | 228 |

An authoritative raw bank feeds all seven recovered runtime adapters. They no
longer reconstruct native inputs from Hz, normalized display values or the
former 1x–4x Quality menu. This fixes High Cut: the importer used a ten-octave
display curve, while the runtime adapters inverted a different curve. The
raw127 endpoint remains exact even though the compatibility Hz carrier is
capped at its historical preset-format maximum of 20000 Hz.

Physical inversions remain available for explicitly legacy `EffectsSettings`.
They preserve the legacy renderer contract; they are not used when the native
raw bank is present. Historical dense presets containing only the two Quality
metadata fields remain readable. Partial new dense raw banks are rejected.
The six added metadata fields use hidden storage and consume no compact MPC
control aliases.

Live edits mirror the editor, raw alias and original byte. State replay must
retain an unsupported original selector until an explicit supported selector
gesture replaces it. Invalid native coordinates reject admission instead of
being silently repaired into valid audio inputs.

A first gesture before audio starts migrates untouched controls from retained
original bytes, preserving historical lossless Quality metadata. Queued Off
selections also project their original byte and hidden metadata into a save
before the audio callback runs. Native Off (0) survives both live input and recall.

The removed oversampling menu retains its three published host slots as dormant
state. The complete production permutations match the frozen `731364c` baseline
exactly: 2,090 grouped slots and 4,009 legacy slots, within the existing 4,096 limit.
Dropping these unused menu slots would shift later MPC parameter indices even
though canonical IDs and compact aliases remained unchanged.

This is a control-coordinate correction. Hard4 still uses the legacy
approximation, and complete original program ownership, streaming and other
control consumers remain unfinished. Hard's mutable voice-template lookup
cells cannot be replaced by a frozen table or guessed memory. The distortion
software bypass also remains a separate Virion control. None of these paths
is qualified by exact editor readback or receiver-word tests.

The [validation receipt](../validation/ti2-native-distortion-coordinates.json)
records passing optimized and UBSan contracts (1,946 cases each), 13,141 binding
inverses, and 768 actual MPC coordinate edits in each host profile. It also
covers assigned Drive, first edits before audio, queued saves, unsupported
selectors, old Quality metadata, and exact factory state/Patch/audio equivalence
within the current engine across all 256 programs.

The full native build and test gate passes with 294 compiler invocations.
Both desktop architecture syntax checks pass. All 50 native skin checks,
catalog/alias/static-panel checks and seven build-resource checks pass. The
release-optimized native SDK plugin passes all 19 smoke checks with no warnings
or failures; all 2,090 advertised parameters restore and its chunk re-saves
byte-identically. The legacy renderer cohort matches frozen `731364c` exactly
across 15,360,480 output bytes. This is preservation of the declared legacy
cohort, not a firmware comparison for Hard.

The receipt retains the failed attempts and their fixes, including the
published-slot regression. Completed scratch, binaries and audio are removed;
private source resources stay in place. This checkpoint does not qualify wet
TI2 audio for every preset, a rebuilt desktop VST3 runtime, ARM/device behavior
or physical MPC performance. The strict frontend completion gate remains failed.
