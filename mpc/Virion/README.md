# Virion for MPC Standalone

Play and edit Virion on your MPC with its touchscreen controls and Q-Links.
For DAWs, see the [desktop VST3 guide](../../desktop/README.md).

[See the full MPC user guide](../../docs/user-guide.md#mpc-standalone) for control descriptions and Virus patch workflows.

## Install

Requires MPC OS 3.10.1 or later. On OS 3.11, turn on **Enable Enhancements**
and **External Plugin Support** under **Preferences → Enhancements (Beta)**.
MPC Sample supports effects only. Virion requires an instrument plugin slot.

1. Unzip the MPC package and copy the entire **FreqHeads - VST - Virion**
   folder into **VST2 Plugins** at the root of your MPC drive, USB drive, or
   SD card. Keep its name and all of its contents, including **Content**.
2. Open a plugin track on the MPC and select **Virion** under **External
   Plugins**.
3. Choose a preset from **MAIN → PRESET** and play it with the pads or a MIDI
   keyboard.

If Virion is missing from **External Plugins**, check the drive folder and OS
preferences above. If you need an installation package, see
[Build and verification](#build-and-verification).

## Touchscreen pages

| Tab | Controls |
| --- | --- |
| **MAIN** | Browse presets, play the three Soft Knobs, and adjust filter cutoff and resonance. See oscillator, filter, and envelope previews. |
| **OSC** | Edit both primary oscillators side by side on **Oscillators 1 + 2**. Open **Common / FM / Mixer** for sync, portamento, FM, and mix levels including the sub oscillator and ring modulator. Open **Osc 3 / Unison / Noise / Punch** for those four sections. OSC 3 offers **Off**, **Slave**, and **Classic**. |
| **FILTER** | Edit both filters on the first page. Open **FILTER COMMON** for routing, balance, cutoff link, saturation, and the other shared controls. |
| **ENV** | Edit Amp and Filter on the first page. Choose **MOD ENV** to edit Mod 1 and Mod 2. |
| **LFO** | Edit LFO 1 and LFO 2 and see their waveforms. |
| **FX** | Reverb and Delay, Chorus and Phaser, Distortion and Analog Colorizer, and Atomizer and Filter Bank. Each effect has a bypass switch beside its name. |
| **EQ** | Choose Low, Mid, or High and drag on the response graph to edit frequency and gain. Use the Mid Q knob to set the bell width. |
| **ARP** | Open **ARP** for steps 1–16 and **ARP17–32** for the second step bank. |
| **MATRIX** | Edit the six modulation routing slots. |
| **SETTINGS** | Set key mode, glide, patch gain, master volume, pitch bend, and Soft Knob assignments. **SETTINGS 2** shows engine controls and voice statistics. |

**EQ**, **ARP**, **MATRIX**, and **SETTINGS** use function positions 7–10. Access to those
positions depends on the MPC model and firmware.

The Virus TI modulation matrix has six slots. Choose one source and up to three
destinations per slot, then set an amount for each destination. Tap a **Source**
or **Destination** field to open its searchable list. Use the search box,
scrollbar, or data wheel to find an option. Tap a row to highlight it, then tap
**Select**, double-tap the row, or press Enter or the data wheel to apply it.

On the ARP pages, tap a numbered step to toggle it and adjust its velocity
and length. The arpeggiator follows the MPC tempo.

### Soft Knobs and Q-Links

In **SETTINGS**, use the searchable destination selector below each Soft Knob
to assign it. Tap the name above the knob to rename it. The live knobs and
their captions appear on **MAIN**, with **Soft Knob 1**, **Soft Knob 2**, and **Soft Knob 3**
assigned to Q-Links 1–3. In Screen Q-Link mode on a four-knob MPC, tap an
assigned control to focus its bank.

Projects saved with an older plugin version can show a wrong control name or
**Plugin Parameter** followed by a number. Reassign those knobs in the MPC
Q-Link editor. Fresh projects use the current factory assignments.

## Presets and user files

Virion opens on **Init** and includes 256 EDM presets. **Init** appears first
in both the MPC and Virion lists. The MPC title follows a Virion preset change
on the MPC’s next normal screen refresh. Tap **PRESET** on **MAIN** to open the list.
The current preset is highlighted when it appears in the results. Use the
wheel or scrollbar to browse, or type part of a name in the search box. Tap
a result to highlight it, then tap **Select** or press the wheel or center
navigation button to load it. You can also double-tap the result. The arrows
beside **PRESET** step through the matching sounds.

Open **CATEGORIES** to toggle one or more categories, then tap **Done**. A
preset matches if it belongs to any selected category and its name matches
the search. **All / Clear** resets the category and Favorites filters. **Clear**
on the search keyboard empties the search. The count shows how many presets match.

Tap the star beside the active preset to add or remove it from Favorites.
A filled star marks a favorite. Choose **Favorites** in **CATEGORIES** to see
those sounds. Other selected categories and the search still apply. Virion
saves favorites on the installation drive.

**SETTINGS** shows the two category tags stored in the current patch. The
**CATEGORIES** picker lists the tags found in the loaded library. Each tag is
one of the TI2's built-in categories. To change a tag for use on a TI2, update
the patch in Virus Control or on the hardware, save it as Virus SysEx, and
replace the file in `Virion/Patches/`. Reopen Virion to rescan the library.
Presets without tags appear under **Uncategorized**.

Put personal `.virion`, `.syx`, `.sysex`, `.mid`, or `.midi` files in
`Virion/Patches/` at the root of a mounted MPC drive. Virion also checks
subfolders. Save your project and reopen the plugin instance after adding
files. Individual sounds from a bank appear under **User**.

### Preset compatibility limitations

Virion skips TI patches that use external audio input or Vocoder. Other
patches in the same bank remain available. Imported TI sounds can differ
from the original hardware, and some need the local resources listed below.

## Single mode and multiple instances

Each instance plays one patch. To play several sounds together, add Virion
to a separate plugin track for each patch and route your sequences or MIDI
to those tracks.

## Engine and voice settings

Find these controls and readouts on **SETTINGS 2**.

- **Engine Thread** enables worker rendering when the host next starts plugin
  audio. **Engine Workers** selects 1–4 workers per instance. Each active
  worker provides up to 16 synthesis voices. With four active workers,
  Unison 4 uses four voices per note and can hold up to 16 notes before
  patch-specific limits. Release tails also occupy voices.
- **Voice Budget** adjusts the note limit for patch complexity and takes effect
  when the host next starts plugin audio. Check **Usable notes** for the
  current patch and **Voice limit** for the active synthesis voice ceiling.
  Mono and Hold use one bank. Some polyphonic patches also use one bank,
  including those that modulate Portamento or combine Glide with an active
  arpeggiator.
- **Audio Engine** shows **Underrun** when worker audio is missing, **Late**
  when a callback exceeds its time limit, and **Both** when both are flagged.
  The missed count stays visible after the light clears and resets when a new
  instance opens. If audio drops out repeatedly, try fewer notes, less
  Unison, or a higher host buffer setting if available.
- **Voice Steal** lights when a new note replaces a held or sustained note.
  **Release tail reused** means a fading note was shortened to make room.
  Lowering Unison or shortening long release tails can leave room for more notes.

## Optional local resources

Some presets use additional resources. Keep these files in the plugin
folder's **Content** directory. If some presets are silent, check for
missing libraries. After restoring the files, save your project and reopen
the plugin instance. Keep the same resources available when moving a
project to another MPC.

| File | Used for |
| --- | --- |
| `ti2-oscillators.tables` | Recovered TI2 oscillator tables, including HyperSaw and native wavetable controls |
| `ti2-waves.t2w` | Decoded identities for TI2 presets and explicit Wavetable, Wave PWM, Grain and Formant selections. These sources also need the TI2 oscillator tables. |
| `ti-wavetables.vwt` | Sampled wavetable data for saved portable Virion patches |
| `classic-waveforms.vcw` | Classic spectral waves |
| `ti2-envelope.tables` | TI2 amp and filter envelopes |
| `ti2-filter.tables` | TI2 filters and saturation |
| `ti2-arpeggiator.patterns` | Factory arpeggiator patterns |
| `ti2-effect-presets.tables` | TI2 effect profiles |
| `ti2-character.bin` | Complete22773-byte bundle for all native Character selectors; earlier 21,634-byte bundle supports fixed/Widener/Cabinet profiles, with the complete bundle required for native Vintage3 |
| `ti2-analog-boost-word.bin` | Native Analog Boost only; included in the full Character bundle |
| `ti2-analog-boost.bin` | Legacy Analog Boost grid; cannot satisfy native Character admission |
| `ti2-phaser.bin` | Phaser |
| `ti2-equalizer.bin` | Native TI2 EQ; required for authored nonneutral gains or possible Mid Gain modulation |

If every preset is silent, check the track's MIDI input and volume first.

## Build and verification

See [Build Virion for MPC Standalone](../../docs/build.md#mpc-standalone).

## Native DSP development

The recovered native TI2 source/matrix binding and its verification are described
in [the source/matrix report](../../docs/research/ti2-source-matrix-binding.md). The complete ordinary MIDI renderer and engine-wide
fallback removal remain unfinished.
