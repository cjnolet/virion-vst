# Default preset library

`factory.json` selects **Virus TI EDM Soundbank 2015** as the default bank and
indexes all 256 original patch names/program numbers. Both MIDI banks in
`ti-edm/` are unmodified copies from the user-supplied
`Virus_TI_EDM_Soundbank_2015.zip`; source and file checksums are recorded in the
index. Both banks contain 128 TI single-preset dumps. All framing and both
checksums of every patch have been validated.

Native playback is being implemented and remains marked `pending_validation`.
Catalog inclusion does not establish correct playback: each patch must pass
native import, required-feature checks and TI2 reference validation. The six
existing native diagnostic patches remain available for engine tests.
Input and Vocoder TI presets are temporarily excluded from the runtime preset
library, including user banks under `Virion/Patches/`. This checks both category
tags and active Input/Vocoder modes. All 256 bundled EDM presets remain available.
See the [MPC user guide's preset compatibility limitations](../mpc/Virion/README.md#preset-compatibility-limitations).

Firmware and reconstructed firmware data are not included.
