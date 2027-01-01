# Repeated OSC and FILTER openings on MPC

Earlier stopped-playback comparisons narrowed the problem to the native plot
scenes. Removing the response drawings made FILTER openings consistent.
Removing both OSC plot families made repeated OSC openings consistent in one
comparison. Leaving either plot family installed could still reproduce the
slowdown. Freezing the graph inputs, removing only the FILTER motion preview,
and substituting an OSC renderer with 96 separate Path widgets per source
failed to prevent it. The earlier compact FILTER reduced the slowdown but
missed narrow peaks and notches.

The adapter's earlier unchanged-state visit tests recorded flat graph
computations, host notifications and queue scans. In the current dense skin,
MAIN declares 660 native placements, including 350 Envelope leaves. Its
filter previews are each 241 by 53 pixels. OSC 3 has a single scope and 173
placements in total. MAIN exceeds both slow editors in total placements.
The hardware comparisons implicate the host's handling of those editor
scenes. The retained object or allocation responsible for the growth remains
unidentified.

## Compact editor profile

The profile reduces the amount of native UI state required for a live editor
trace. Both paired OSC waveform families use one set of 48 Path widgets per
oscillator. The live trace uses the original waveform samples or wavetable
Position projection. The reference stack retains its loaded tables and layer
count. FILTER still evaluates the detailed response bins, including moving
Cutoff and Res. It removes line vertices only when the rounded trace stays
within one logical vertical pixel. Two banks per filter let the adapter
publish a completed trace before it becomes visible.

| Editor | Baseline native placements | Compact native placements | Envelope placements |
| --- | ---: | ---: | ---: |
| MAIN | 660 | 660 | 350 |
| Paired OSC | 627 | 483 | 250 → 10 |
| OSC 3 | 173 | 173 | 48 |
| FILTER | 311 | 231 | 144 → 0 |

Counts include gated placements. The 64 filter Paths use two banks. At most
32 are visible together.

The build keeps the original grouped host parameter positions and appends
the read-only Path carriers. MAIN, OSC 3, preset state and audio use their
existing processing. Each Path text fits the SDK's 31-byte display limit.

```sh
python scripts/build_mpc.py --sdk /path/to/mpc-plugin-builder-sdk \
  --target all --dense-wavetable-paths --compact-editor-paths
```

Supply the same local TI2 resources as for a normal build. The profile needs
its matching skin, binary and Content markers. Standard builds leave the
profile off.

## Offline checks

The SDK skin validator reported zero errors and warnings for both profiles
with all 113 referenced images present. The first 1,856 host slots and all
three Q-Link files match byte for byte. The compact profile appends 161
read-only carriers.

The resource-backed adapter test checks live Classic and wavetable edits,
independent Cutoff and Res changes, and publication of both filter curves
before each bank switch. MAIN samples, nonzero stereo audio and saved
project and preset bytes matched the dense baseline. After the filter
detail frame settled, 50 simulated editor readbacks and unchanged control
echoes added no graph computations, Path callbacks, filter bank switches or
host-update scans. The unfenced check once caught a pending detail
calculation. The same calculation occurred in an idle run with no host
reads or writes.

The curve test covered 599,040 filter traces at 44.1, 48, and 96 kHz. It
swept all 128 cutoff settings and 14 resonance settings, including the
extremes, across portable, measured Classic, analog and linked filters.
The largest trace used 11 of the 16 available Path chunks. Every trace
stayed within one logical pixel of the previous detailed centerline.

The optimized macOS, ARM32 and ARM64 libraries compiled. Both assembled
profiles passed strict SDK validation. The macOS SDK host passed 19 checks
for each profile, including byte-identical state re-save.

After integrating the MAIN preset Q-Link fix, the resource-backed renderer
test still matched stereo output and saved state byte for byte. Both MAIN
Soft Knob preset recall tests passed. A short SDK randomization run reported
a state mismatch on the compact map. The same check failed on the
pre-renderer binary with that map, and a repeat on the renderer binary
passed all 19 checks.

## MPC XL result

The compact editor build from `91b8892b` failed on an MPC XL running MPC OS
3.11.0.12. After all 148 installed files matched the validated package and
the app restarted, the user reported broken oscillator waveforms and filter
displays and missing envelope drawings. The previous 143-file package was
restored and matched byte for byte. Its original renderer profile was
restored, and the MPC app restarted successfully.

The SDK host exercises geometry publication. The MPC firmware owns native
plot drawing and tab activation. The failed package also included newer UI
code than the rollback, so this comparison cannot isolate each symptom to a
particular renderer or widget. Repeated opening time remains unmeasured.
A future comparison should establish correct live plots on the MPC first,
then measure early and late redraws under the same patch and stopped
transport.

The corrected package based on main retained the current tabs, controls,
Q-Link maps and 100-slice wavetable references. It uses the standard native
OSC and FILTER plots and one unconditional ADSFR widget with a live fade
binding per envelope. The SDK host passed all 19 checks, and all 147
installed files matched the corrected package. The MPC app restarted
successfully. On-screen redraw remains a hardware check.
