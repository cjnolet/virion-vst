# FilterBank comparison with OsTIrus

TI-imported BP VariSlope now runs as an insert in Virion's normal legacy
signal path. Poles and Slope affect the response independently. Changing
cutoff, resonance, or slope preserves the filter's integrator history.
Filter Bank Off clears that history. In this mode, the saved Mix value is
retained in presets and projects and has no effect on playback.

The BP model approximates the measured response with a band-pass cascade
and resonance peak. The normal imported BP path uses it automatically.
Native-authored, Expanded Effects, and research modes retain their previous
FilterBank processing. The Settings Global FX count includes active imported
BP VariSlope even at stored Mix zero.

## Factory EDM comparison

The baseline was Virion `57bb301`. The tests used all 256 original EDM SysEx
programs, the calibrated stock OsTIrus TI2 software reference, and the
existing 48 kHz, 256-frame chord fixture. Each six-second render used the
preset's tempo and an offset of zero. Gain, pitch, and timing were unfitted.
The reference contains 248 distinct WAV hashes and eight duplicate pairs.
All 256 original WAVs, SysEx captures, version-12 readbacks, and diagnostic
logs passed their recorded checks.

The campaign used 100 distinct investigators. The private ledger records
the completed control, preset, implementation, and validation reviews.
Twenty-five independent negative-control shards cover all 251 unchanged
programs.

Held spectral error in dB and level error (Virion minus OsTIrus) in dB

| Preset | Spectral before | Spectral after | Level before | Level after |
| --- | ---: | ---: | ---: | ---: |
| Thalium | 12.68 | 10.16 | −5.39 | −11.92 |
| Shaven | 29.89 | 13.36 | −28.89 | −12.59 |
| Plastio | 29.32 | 13.99 | −22.10 | −9.96 |
| Droplet | 60.29 | 47.46 | −20.68 | −14.76 |
| Atom | 27.21 | 15.43 | −24.02 | −16.70 |
| Mean spectral error | 31.88 | 20.08 | | |

All five improved spectral error in the attack, held and release regions,
and over the full render. The other 251 renders were byte-identical. Both
Virion runs had 36,645 rail-indicator samples across the same 35 presets,
none in the five changed programs. Neither had a silent preset. Waveform
SNR worsened in 15 of the 20 affected preset/region comparisons. The bank
measures a spectral improvement with audible differences still unresolved.

Thalium illustrates the level tradeoff. Its held level is 11.92 dB below
OsTIrus with the corrected FilterBank. Using the same MIDI fixture and
verified live controls, the gap drops to 8.72 dB with FilterBank Off and
6.22 dB with FilterBank, Chorus, and Delay Off. The remaining gap cannot
be assigned to FilterBank alone. The same on/off tests on Shaven, Plastio,
Droplet, and Atom also retain held level differences with FilterBank Off.

## Isolated controls

- A +16 Mod Wheel route at raw cutoff 48 reaches the equivalent of raw 80
  on OsTIrus at full wheel. The maximum measured difference from the
  static-80 reference was 0.00003 dB across seven probe notes. Virion reaches
  79.75 under its current continuous mapping. At zero wheel, OsTIrus matches
  its static-48 render byte-for-byte. Other route depths remain open.
- Four XFade families were measured at cutoff 45 with Low, midpoint, and
  High Shape. The 2-, 4-, and 6-pole high-pass endpoints reject the existing
  last-stage high-pass residual model. The 1-pole midpoint is effectively
  dry. For 6-pole XFade, a linear endpoint blend misses intermediate Shape
  by up to 6.49 dB, and raising Resonance from 0 to 40 raises the measured
  low-pass cutoff response by 12.95 dB. The endpoint study does not qualify
  an XFade replacement.
- With FilterBank Ring fully wet, OsTIrus's two strongest sidebands put the
  carrier at about 243 Hz for raw Frequency 30, 0 Hz at 64, and 145 Hz at
  94. Virion's legacy wet model uses about 103 Hz, 658 Hz, and 3,382 Hz at
  those settings. OsTIrus also preserves the probe's held RMS at full wet
  to within 0.01 dB at both 64 and 94. This identifies a separate carrier
  and level-law mismatch in FilterBank Ring.
- Frequency Shifter at raw 94 produces sidebands near 295 and 584 Hz from
  the 440 Hz probe. The center Shape includes both sidebands. Moving the
  left Shape from 0 to 127 switches the dominant left sideband and
  suppresses the other by about 47 dB. The right Shape behaves the same
  way on its own channel. Virion's admitted legacy shifter renders the
  same PCM across these Shape edits and shifts the probe by about 9.38 kHz.
- The five controlled preset contrasts each use a four-way FilterBank
  on/off and connected-control test. Their receipts retain both engines'
  rail counts and the original readback hashes.

## Reproduction

Run the existing `comparison/edm_preset_campaign.py prepare` against the local
sealed reference bank, then `measure` for the baseline and candidate using
the same pinned DSP Lab revision and resource cohort. The private
`filterbank-100` report folder retains the scalar metrics, receipt hashes
and specialized control recipes. Reproducible test audio is generated and
cleaned by DSP Lab's case workspace.

The native C++ and Python comparison suites passed. The rapid modulation
check covers four rates and zero tracked allocations. The FilterBank test
also passed with AddressSanitizer and UndefinedBehaviorSanitizer. The
native MPC adapter test passed 256 patch snapshots and 44.1/48 kHz
lifecycle, latency, audio, block-invariance, and allocation checks with
the pinned resources. Physical TI2, MPC playback, and listener acceptance
need their own comparisons.
