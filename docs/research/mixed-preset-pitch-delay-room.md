# TI2 pitch, Classic Delay and Room parity

This integration corrects the nonlinear fixed LFO1 pitch depth and the fixed
LFO3 square pitch curve. It also corrects Matrix key follow and constant source
words, the direct OSC1 and OSC2 pitch receivers, and the scale of bipolar LFO3
and Arp Input at those receivers. The queued MIDI router and per-slot
controller publication retain their existing paths.

With the recovered coefficient resource loaded, the ordinary imported Classic
Delay path applies Color before writing the delay history. Classic modes 1
and 2 subtract feedback on this path. Delay modulation paths entered through
the existing modulation selectors retain their separate implementation.
The Room correction changes the free predelay target denominator. The native
regression checks cover the measured target words and the existing clocked
target.

## Frozen comparison

The original qualification used source `1f600f9`, locally held TI2 resources,
and firmware-backed OsTIrus at 48 kHz. It covered 256 EDM programs and 256
randomly selected MPC user programs after excluding empty programs and those
requiring external audio. The campaign sealed 500 independent investigator
receipts covering 512 qualified programs. The comparison used the original
timeline and levels without fitted gain or alignment.

| Measure | Baseline | Candidate |
| --- | ---: | ---: |
| Median held spectral error | 8.689 dB | 8.405 dB |
| Median absolute held level error | 2.827 dB | 2.984 dB |
| Near-rail samples | 79,068 | 78,993 |

Held spectra improved for 184 programs and regressed for 147. The remaining
181 Virion renders were byte-identical. Four programs acquired near-rail
samples under the LFO1 correction. Targeted ablations traced the new peaks
through distortion, Chorus into Phaser, Delay and filter resonance, and the
pre-Chorus effects path. For another program, flat Mid EQ cleared a Matrix
pitch and Delay headroom regression. The continued effects and level
differences limit the scope of the sonic result.

The frozen candidate built for native, ARM32 and ARM64 and passed the
resource-backed 256-factory-preset checks. The full SDK host reported 63
state readback differences, including the preset count and filter plot values.
The compact host reported one live Active Global Effects readback difference.
These failure signatures also occurred in the earlier stock control. The
SDK host checks remain open for release qualification.

The frozen source patch has SHA-256
`c5babf466e1da891a88719bfdf441bf68ca1889c12a6e4d25e43f8f653d52f5f`.
The sealed campaign audit has SHA-256
`630905ab9c2835528baf6934d3902dc4ce7f91c0d10eb714f9ef5bc1941c4d5d`.

## Integration check

On `84da63c`, a targeted replay of 20 programs covered known improvements,
regressions, and an unchanged control. Eighteen integrated renders matched the
frozen candidate byte for byte. Two required fresh original renders, and both
original hashes matched the archived reference. Against the integrated main
baseline, nine held spectra improved, ten regressed, and one render stayed
identical. The targeted replay receipt has SHA-256
`91848518e06f359a99e6f819aef60fdff373687b30916b6fdc7705892e23c14d`.
