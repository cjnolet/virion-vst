# Serial voice saturation and Classic Clock 17

The candidate adds Serial Shaper and Serial Digital in the selected TI
voice topology. Serial Shaper uses the existing Shaper data. Serial
Digital uses the v6 filter resource, which adds its own output-gain
table. The loader still accepts earlier resources. Classic Clock 17
uses the measured long-clock fold for the qualified imported Simple
and Ping Pong modes at 44.1 and 48 kHz.

The comparison uses the 256 EDM factory programs, a calibrated local
OsTIrus TI2 software reference, audio at 48 kHz and 256-frame blocks.
Each 288,000-frame capture plays MIDI 48, 55 and 60 at velocity 100.
The raw comparison uses zero offset and no sample normalization.
Native and reference renders use the same authored program controls.
The reference snapshots require both DSP mappings, complete control
readback and zero faults.

Eight presets change across the bank on main revision `ffbe2de`
with the eight matched native resources. The other 248 native
PCM hashes match. The bank goes from 39,398 near-rail samples to
28,594, with no new preset reaching rail. Whole-spectrum error falls
for three of the affected presets and rises for five. The two
Beam KS entries clear their 5,402 near-rail samples per entry and
their release level gap narrows to 16.77 dB. The full-render level
deficit for 3RD RUMBLE falls from 32.40 to 13.62 dB. PD Bass BC and
DgtlPlk BC still have release regressions.

Clock and saturation checks cover the within-mode controls separately.
The focused native tests cover both Clock 17 rates and legacy filter
resources and pass address and undefined-behavior sanitizers. The SDK
wrapper builds native, ARM32 and ARM64 code, runs
the factory and state tests across all 256 programs and validates the
full and compact host interfaces. The full profile passed 19 checks
and reported 514 reserved unnamed slots. The compact profile passed
19 checks with zero warnings. The packager's validator reported zero
errors and warnings. These checks use DSP Lab commit
`d3e846f065775c83675aef5d7430f9ff16f81b85` and are offline.
