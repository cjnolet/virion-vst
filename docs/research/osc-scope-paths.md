# Opt-in OSC Path renderer

This experiment tests whether the native Pitch Envelope waveform widgets cause
OSC opening time to grow after repeated visits. It is not a confirmed fix.
The accepted diagonal-join correction is the baseline (`463e01c`). Removing
OSC Focus outlines did not stop progressive growth on hardware; this profile
restores those outlines.

Build with the pinned DSP Lab environment and the ordinary private resource
cohort:

```sh
python scripts/build_mpc.py --sdk /path/to/mpc-plugin-builder-sdk \
  --target all --dense-wavetable-paths --scope-paths
```

`--scope-paths` requires the dense wavetable profile and is off by default.
Both the generated OSC skin and the `VIRION_SCOPE_PATHS_1` runtime marker are
required; do not copy the skin onto an older binary or enable the marker alone.
Ordinary builds remove a stale marker from their generated runtime bundle.

Only the Classic/HyperSaw waveform nodes on OSC change. Each oscillator uses
96 native Path widgets with square-capped, four-pixel-wide filled ribbons.
Endpoints keep the existing 512-level quantization. Each display string packs
two endpoints into one read-only, unused dense-wavetable reference slot; all
canonical parameter IDs and their order stay unchanged. The compact host
profile includes these extra read-only bindings without moving sound controls.
MAIN retains its existing scalar waveform transport. The six dense 3D wavetable
surfaces, controls, visibility gates, Q-Links and Focus outlines are preserved.

The native parameter display ABI allows at most 31 text bytes. Path coordinates
are whitespace separated and begin with JUCE's implicit move command. Tests
exhaust all 262,144 endpoint pairs, checking exact packed transport, parseable
closed quads, nonzero area and bounds. Runtime integration compares the
profile-on and profile-off plugin with the same local resources, checking all
288 interval texts per frame through Classic/HyperSaw/Classic switches,
identical MAIN samples and exact stereo note output at 48 kHz / 128 frames.
Skin tests require all other nodes and definitions to remain identical, and
verify stable editable host slots and Q-Link mappings. The dense-surface host
test also requires the newly bound OSC transports to generate no traffic while
their wavetable surface is visible; other unused slots remain omitted.

Host checks do not instantiate the MPC widget lifecycle or prove a loading-time
improvement. After separately authorized installation and restart, repeat about
20 MAIN-to-OSC visits with the same Classic preset and playback state. Check for
progressive growth, diagonal seams and clipping; also check HyperSaw and 3D
wavetable clarity. If growth remains, reject this hypothesis and preserve that
result. Keep the profile opt-in until hardware acceptance.

Local experiment records, resource hashes and validation receipts live under
`recovered-ui/osc-scope-paths/` in the workspace root, outside the public source
repository. Private resources and screenshots remain local.

## Offline validation

The all-target build completed for native, ARM32 and ARM64. The adapter,
resource-backed 256-program, engine-worker, sample-rate, wavetable surface,
filter-display and control checks passed. The formatter exhaustion, three
scope skin tests, 23 native skin checks and nine panel checks passed. Both
full and compact host simulations passed all 19 functional checks, including
byte-identical saved-state round trips. The compact host reports 1,786 empty
parameter names: these match exactly the deliberately unbound compatibility
slots in its 4,009-slot projection; there are no other host warnings.
The runtime switch test preserves exact stereo samples and MAIN geometry.

The first broad run reached its 900-second command limit after passing the
adapter suite. Validation resumed from that point using the same artifacts
and production compiler flags. Two test assumptions were corrected: changing
`MPC_PLUGIN_FOLDER` does not change the SDK's cached resource root within one
process, and the opt-in profile intentionally binds previously unused dense
reference slots. Neither correction changed production code. Hardware
qualification remains pending; no loading-time improvement is established.

## Hardware result and combined renderer isolation

After the explicitly authorized 120-file installation was read back, every
SHA256 matched and the MPC application restarted successfully. The user then
reported: **"The loading still slows down"**. The Path-scope substitution did
not eliminate growth. No separate waveform/3D appearance acceptance was given.
Keep it experimental; this result does not identify a native leak or listener.

The next skin-only diagnostic uses the same binary and parameter profile. It
removes drawing descendants only from `NativeWavetableSurfaceEditor0/1/2`,
retaining their shields, all 288 Classic/HyperSaw Paths, controls and MAIN.
Replacement lists remain present so their loading is not conflated with
construction of the drawing descendants. This removes 120 expanded Envelope,
three Path, three Separator and three Label placements from OSC. These are
static description counts, not native allocation/lifetime measurements.

```sh
python -B mpc-skin/scripts/prepare_osc_curve_comparison.py \
  --sdk /path/to/mpc-plugin-builder-sdk --archive /path/to/verified-path-profile.zip \
  --out /path/to/fresh-candidate --host-parameters 4009 \
  --without-osc-table-widgets
python -B mpc-skin/tests/osc_table_isolation_test.py --sdk /path/to/sdk
```

The transform requires the complete Path-scope profile, rejects definitions
shared with other tabs or interactive descendants, and proves that restoring
only three `componentsData` arrays recovers every ordered input field. Four
focused tests and four existing comparison tests pass; SDK skin validation of
the actual staged package reports zero errors and warnings. No binary changes
or audio behavior changes are part of this diagnostic. Wavetable drawings are
intentionally absent only on OSC; MAIN retains them. Do not install as a
permanent correction.

The older wavetable-widget isolation retained Classic Pitch Envelopes and still
slowed on later visits. This combined test removes the remaining OSC table
renderer while retaining the newer Path scopes. A positive result would narrow
which renderer combinations reproduce growth; a negative result would move the
investigation beyond those Envelope drawing descendants. Neither outcome alone
proves a particular allocation or observer mechanism. The candidate is not
installed; obtain new saved-project install/restart authorization and repeat
about twenty MAIN/OSC visits with the same Classic preset/playback state.
Local protocol, candidate and validation receipts are under
`recovered-ui/osc-paths-without-table-widgets/` in the workspace root.
