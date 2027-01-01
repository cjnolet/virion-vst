The 0.1.12 single-root navigator (`6279399`) locked an MPC XL during loading.
No backtrace established the cause. The standard build now uses MPC tabs and
keeps the single-root navigator available for isolated research.

# MPC skin development

Editable skin support lives here.

## Source layout

Skin generators and preview code live in `mpc-skin/scripts/`; fonts and source
artwork belong under this directory as well. General build, test and comparison
commands live in the repository's `scripts/` directory. SDK-required project
inputs and generated `skins/` / `Plugin Skins/` outputs keep their package layout.

The standard `scripts/build_mpc.py` wrapper generates the native-tab skin and
runs its focused checks. The following commands generate and check that skin
directly from the repository root.

```sh
python mpc-skin/scripts/build_mpc_skin.py --sdk /path/to/mpc-plugin-builder-sdk --native-tabs
python mpc-skin/tests/mpc_skin_test.py --sdk /path/to/mpc-plugin-builder-sdk --native-tabs
```

For single-root research, use the same commands without `--native-tabs` in a
separate checkout. Both variants generate the skin and navigation bindings in
the same paths within their checkout.

For the recent oscillator display regression investigation, the opt-in
[curve construction comparison](../docs/research/osc-curve-regression.md)
stages an earlier renderer construction from an exported package. It is not
a confirmed fix and does not change standard skin generation or install it.

## Shared controls

Rotaries use native `GenericNoLabel` knobs; faders and ARP velocity displays
use native `ColourBar` sliders. `mpc_control_theme.install` gives selectors
native panel fills while preserving their labels, touch handling, bindings
and focus. `mpc_static_panels` turns fixed panel captions, fills and grids into
native Labels, backgrounds and Separators. All selectors use explicit option
panels, including filter modes; shared translucent button images sit above
native captions so the native Button remains the touch target.
Tapping an option applies it and closes the panel. In menus with a wheel
cursor, turning the wheel browses across ten-option pages and pressing it
confirms the highlighted option. The larger × cancels. The native oscillator
Type, Wavetable and FM Mode menus use direct touch selection, with page
buttons on longer lists. Wheel browsing and confirmation use normal input
mapping independently of audio rendering.

Live oscillator, filter and LFO curves use native `Envelope` / `Pitch`
geometry. Each clipped cell shows three straight intervals from four shared
readonly y samples; its native hold/release region is outside the clip.
Explicit size-one transparent handles avoid zero-means-AUTO layout. All time
stages use native Fixed constants; the retained VST timing carrier is legacy
state only. Waveform cells redraw one full shared interval across clipped stroke
ends; filter and LFO cells share an endpoint handle and one pixel column. The existing four ADSR
editors remain independent native controls. Amp and Filter share slope-aware
drawings on Main and ENV: raw slope 0–63 falls, 64 holds, and 65–127 rises.
Hold uses native ADSR; the two moving sustain views use native Pitch's extra
level before release. Exclusive handle gates select the view directly from the
existing slope parameter; no audio processing or parameter IDs change. The
normalized stage widths are schematic, not recovered TI2 timing. Mod 1 and Mod 2
retain ordinary ADSR, since they have no sustain-slope control.

The display worker publishes changed source, filter and LFO scalar points
automatically through bounded host callbacks, including while audio is idle.
The source overview and analytic editors share waveform samples. Filter previews
alternate between two hidden staging layers so the worker can publish a complete
frame before showing it. The detailed curve returns after edits settle. Preset
changes cancel outstanding plot work and refresh the automatic plots. Literal
Text labels use a native Fixed binding so the renderer can resolve their caption.

The MPC builds each native tab on demand and owns its parameter cache.
Oscillator, filter and LFO updates run independently of tab changes because
the host supplies no tab-open notification. The two LFO plots show three cycles
of the selected waveform at any rate, including Sample & Glide and the spectral waves.
The native skin maps canonical parameters 4096 and above through retired
low-numbered graph slots. The mapping applies to skin and Q-Link handles.
Saved projects and presets retain canonical parameter IDs.

Alias assignments are pinned in the schema's `nativeMpcAlias` metadata. Native
tabs do not allocate aliases for the legacy oscillator dial/caption/readout
carriers or unused filter-preview samples (`nativeMpcAliasRequired: false`).
Packed Soft Knob name words remain saved state without host controls
(`nativeStorageOnly: true`). New controls use vacant aliases while existing
assignments stay fixed. Keep the canonical IDs and values when reclaiming a
handle; removing a saved field or renumbering live aliases breaks compatibility.

The research **PAGES** picker supplies explicit page events, normalized Q-Link
proxies and controls shared across modes. Its single native root still creates
the page objects eagerly. The runtime scopes graph work and UI notifications
to the selected page. Its proxy fields are UI state outside the sound patch.
SDK program and chunk loads keep the proxies' setters inert. Tests cover
synchronous host echoes and bounded races between callbacks.

Device checks confirmed that fixed native timing and plugin y values drew
diagonals in clipped cells. The native repair also restored oscillator Type
selection, knobs and the requested oscillator and filter traces. Full acceptance
of the latest native-tab build, including filter frame transitions and overall
responsiveness, is still pending.

The release assembly reuses the SDK's skin walker to keep only referenced
images and enforces a decoded PNG budget below 10,000,000 bytes. Native widget
drawing buffers are separate from this asset budget. Gallery images
are layout previews; the MPC supplies the actual native control theme.

The native MPC **OSC** tab has four pages, in this order.

- **Oscillator 1** shows its waveform and controls for the selected type.
- **Oscillator 2** shows its waveform and type controls, including FM Mode
  alongside Wavetable for table-based types. Both pages offer an Interpolation
  knob for table-based types and place Pulse Width beside the Classic Shape.
- **Common / FM / Mixer** groups sync, Filter Env, Phase Init, pulse-width
  velocity and Portamento. Its FM section
  shows the controls for OSC2's current type and includes filter and velocity
  modulation depths. The oscillator mixer runs along the bottom.
- **Osc 3 / Unison / Noise / Punch** groups the OSC3 editor, Unison, Noise
  Volume and Color, and Punch Intensity.

In Screen Q-Link mode, OSC and Filter Common banks follow the visible control
at each assigned position. Hidden positions read **Unassigned**. The primary
FILTER screen uses its sixteen slots for controls shown in every filter mode.
Analog Drive and Cutoff Link have Q-Links in Filter Common’s Routing / Voice
view.

The OSC3 Type menu offers Off, Slave and Classic. Slave follows OSC2's
waveform, pitch, shape and modulation at the OSC2 mix balance. Classic enables
OSC3's own Shape, Wave Type/Pulse Width, Semitone and Detune, and its level on
the mixer page. Noise Color is neutral at 64. Punch Intensity at 0 leaves the
attack unchanged. Unison includes Mode, Detune, Pan Spread and Phase Spread.

MAIN has read-only oscillator summaries, filter and envelope previews, filter
controls, and the TI Soft Knobs. MAIN and OSC use the same source samples.
OSC 1 and OSC 2 have a 385 × 240 wavetable projection on MAIN and a
721 × 416 projection in their editors. The standard skin draws 17 reference
slices per table display. The dense option draws 100 per surface, using two
native Path bindings in MAIN and one in each wavetable-capable editor. Each slice
shows two periods. The live red trace and the reference paths share nine
horizontal positions, and the red trace tracks continuously as Position changes.
One-frame tables show the centered red trace. Grain and formant plots show the
source table before phase and window processing. The old four-choice type
handles keep their stored ranges, and the algorithm aliases drive the eight-type
editors. The single-root research view retains its OSC Mix and individual
oscillator pages and varies the plot width with the active controls.

Analytic oscillator traces fit their sampled minimum and maximum to the plot
height. Silent or constant traces remain centered.

Each filter panel has a 576 × 192 response graph and two rows of controls.
The response curves use logarithmic frequency and a linear dB scale.
The graphs are read-only, with tuning on the knobs and switches. The separate
Offset alias respects the DSP range without renumbering or narrowing the
legacy saved parameter. Curves and readouts include settled macro/link clamps.
Each filter has Mode, Cutoff, Resonance, Envelope Amount and Polarity,
Keyfollow and two velocity depths. Filter 1 also has four Analog modes.
When Cutoff Link is on, Filter 2 displays its signed Offset.
**FILTER COMMON** contains Routing, Filter Balance, Cutoff Link, Keyfollow
Base, Saturation Curve, Filter Envelope > FM, Sustain Slope and Panorama.
Filter Envelope > FM changes the filter envelope's depth into oscillator FM.
The saturation menu uses the TI2
names (including **Middle**) and all 15 choices. Saturation uses the TI2 filter
tables, with Oscillator Volume controlling drive. The motion
preview publishes 31 samples per filter. The settled response uses 157.

**MATRIX** shows six modulation slots with three destinations per slot.
**TI** and **NATIVE** switch between the two editors for those slots. In the
single-root skin, an older saved route page opens Matrix.

Classic oscillators use one continuous Shape knob: spectral at 0%, pure saw
at 50%, and pulse at 100%. The same Wave Select / PW knob continuously
crossfades the 64 recovered spectral identities below the midpoint; at and
above the midpoint it controls pulse width from 50.0% (square) to 100.0%
(zero-width silence). Wave 1 is sine and wave 2 is triangle. The spectral
selection and pulse width are retained independently when switching regions.
Waveform position, Shape and width changes use the engine's smoothed controls.
Fractional spectral position is saved without renumbering existing parameters
or changing integer-wave presets. Shape shows only a percentage, with waveform
icons at the minimum, midpoint and maximum positions.

The display uses the same recovered integer spectral tables as the audio when
those resources are loaded. Private waveform data stays in ignored Content
files. Native fallback Classic oscillators with phase zero run between notes;
TI-imported phase policies and experimental drift profiles are preserved.
These controls do not establish complete Virus oscillator/analog-drift parity.

Classic OSC1 and OSC2 expose independent Key Follow controls, -64 to 64,
with Norm (32) centered at 12 o'clock and values 31–33 snapping to Norm.
The audible range is -200% to 200%, with MIDI note 60 as the pivot.
Editing a knob enables only that oscillator's
continuous native tracking override. Zero holds the reference pitch; 100%
tracks one semitone per key. Existing imported raw key-follow controls remain
unchanged until an override is edited. These native continuous overrides are
not claimed as a newly recovered TI2 continuous transfer law.
