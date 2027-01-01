# Native TI2 EQ integration

The seven EQ editors now preserve original TI2 coordinates through import,
live editing, snapshots, presets and the ordinary native Engine effect bus.
This closes the EQ coordinate/processor path; complete TI2 control mapping
and whole-chain sound parity remain unfinished.

## Coordinates and persistence

| Existing MPC ID | Original Single ordinal | Range |
| --- | --- | --- |
| `effects.eqLowGainDb` | 223 | 0–127 |
| `effects.eqLowFrequencyHz` | 173 | 0–127 |
| `effects.eqMidGainDb` | 220 | 0–127 |
| `effects.eqMidFrequencyHz` | 221 | 0–127 |
| `effects.eqMidQ` | 222 | 0–127 |
| `effects.eqHighGainDb` | 224 | 0–127 |
| `effects.eqHighFrequencyHz` | 174 | 0–127 |

Desktop IDs84/85/86 edit the Low/Mid/High gain coordinates. Gain neutral is64.
The existing IDs retain their spelling and position; their old physical-unit
ranges change, so older automation needs remapping.

Native EQ now ignores the retained Virion master and three band bypass flags.
Its seven original receiver coordinates own processing, gain modulation,
resource admission and the displayed response. Toggling an obsolete flag cannot
clear original histories, restart the vector clock, suppress a gain gesture or
make a wet native EQ admissible without its resource. Set the three gain
coordinates to64 for a neutral EQ; an already running owner retains its histories
and resource requirement at neutral gain.

MPC removes the four switches and their enable predicates from the EQ page.
Their existing canonical IDs and host slots remain hidden, nonautomatable state
carriers. Band selection, all seven knobs, and the frequency/gain drag controls
remain available. Desktop ID95 is likewise retained as hidden legacy state;
IDs84–86 remain the visible native gain editors. Old native-state bypass flags
no longer silence the EQ: remap that automation to the original gain controls.
Explicit legacy EffectsSettings without native raw coordinates retain their
former bypass behavior. This change does not retire the other effect modules'
software bypass controls or establish complete native control coverage.

The native raw fields are authoritative. Physical fields remain display and
legacy migration carriers. Distinct odd/even Low Frequency coordinates survive
the paired Hz labels; high Mid Frequency coordinates survive the capped Hz
carrier. Migration recovers an original byte only while that byte still
matches the physical carrier, preserving subsequent portable edits. Provenance
is updated when present and is never manufactured for a portable patch.

Eight appended readonly, host-hidden, storage-only metadata records retain the
native validity flag and seven coordinates. Their canonical MPC indices are
6492–6499. They consume no compact control aliases. The preceding6492 indices
and existing alias assignments remain unchanged. MPC snapshots and canonical
save projections carry the metadata. Legacy states omitting the entire group
load; partial groups or invalid values reject atomically.

## Processor and resources

`ti2_equalizer_stream.hpp` separates original50773 coefficient preparation from
its64-sample loops. `ti2_classic_eq_phaser_word.hpp` supplies original gain
lookups and coefficient generation. DSP Lab supplies the fixed signed24/Q22
filter arithmetic. The stream preserves MID → LOW → HIGH ordering, original
floor/saturation transfers, GainXF composition, PART histories and scratch
history ownership. It uses no fitted EQ coefficients.

`ti2_equalizer_runtime.hpp` connects this stream to ordinary Effects and Engine
playback. Coefficients update on a continuous64-frame core clock, independent
of host blocks and voice activity. Matrix117/118/119 retain fractional Q16
receiver coordinates. Input/output float conversion and this clock are declared
adapter policies; the complete original scheduler, lifecycle and bus chain are
not qualified by this integration.

Native wet EQ requires a private `ti2-equalizer.bin` v1 resource, a48kHz core,
and the original effect topology. Neutral gains64 with no possible Mid Gain
receiver need no tables. Soft Knob assignment112, an assigned LFO destination117,
or an owned TI matrix destination117 requires the resource even with a neutral
base gain. Assignment113 is Mid Frequency and does not independently wake gain.

Missing resources or expanded/research profiles reject the patch atomically.
Incompatible rate changes reject before mutation. A selected/running EQ retains
its tables; copied voice banks receive immutable resources. Direct Effects
callers also fail closed for native wet EQ in the expanded profile, including
an initially neutral gain raised by modulation with or without a module mask.
An incompatible profile edit also rejects while a retained original owner is
running at neutral gain, preserving the active patch rather than committing a
configuration that would fail only during processing.

The retained Virion `eqEnabled` record has no effect on native EQ. Its visible
bypass control remains a nonnative UI gap. Explicitly legacy EQ settings retain
the former portable processor for migration/compatibility; this is not complete
fallback removal. Both wrappers load the resource; MPC reports missing EQ with
resource status5. The desktop bundle allowlist and MPC build wrapper include
it. `render-sequence --ti2-equalizer /path/to/ti2-equalizer.bin` loads it before
patch admission and rejects malformed data, unsupported rates and output aliases
before opening the output.

## Verification and limits

Private receipts retain source/resource hashes, commands, scalar results,
failures and scratch cleanup; firmware-derived resources remain ignored.
The [original component record](../validation/ti2-native-equalizer-controls.json)
retains the pre-merge source hashes and cohorts. The
[merge validation](../validation/ti2-native-equalizer-main-merge.json) records
the integrated sources, parameter compatibility and incomplete overall gate.

- Stream checks compare1024 retained vectors, all896 raw input coordinates,
  fractional edits, enable transitions, exact audio/PART/scratch and processing
  allocation behavior against the separately recovered block implementation.
- Engine checks cover bus/reference equality, callback splits, helper banks,
  state migration/malformed input, atomic admission and resource retention.
  Final combined optimized and UBSan runs pass.
- Actual uncut original50773 execution checks generated-offset and authenticated
  48kHz-offset cohorts:1,859,584 exact comparisons, zero mismatches. An earlier
  sandbox run without working MMU mapping is invalid and retained as a failure.
- The MPC adapter passes all896 visible/raw/original-byte/audible-Patch coordinate
  checks and its full state/feature suite. All34 native skin checks pass.
- Import, preset, semantic equality and related regressions pass. The imported
  bank fixture supplies synthetic EQ tables explicitly; that is plumbing
  evidence and does not qualify firmware audio.
- A disposable universal arm64+x86_64 VST3 build passes Steinberg validation
  and actual hosted MIDI/automation/state tests at44100/48000/96000 host rates.
  Each rate checks384 gain readbacks, audible response of all three bands and
  independent-instance state/audio restoration. Host execution uses the local
  architecture; this does not qualify Intel audio or MPC hardware.

The attempted full EDM desktop test remains unresolved: its archived resource
fixture contains FilterTables3 and EffectPresets1, while current full-bank
readiness requires the modern saturation and room resources. It exposed6 rather
than262 programs. The readiness gate and expected program count were not weakened;
the passing desktop cohort qualifies core/native EQ, not the full EDM catalog.
No missing clocks or owner state were invented. Disposable builds, renders and
captured arrays were deleted after receipts were saved.

## Integration with the current MPC editor

The merge preserves the6492 canonical IDs and compact aliases published by
`b16ff77`. The eight storage-only EQ records append at6492–6499. The new EQ
response page and its three drag controls remain available; their gestures
now write original0–127 coordinates. The response uses coefficients from the
original word processor and the same immutable private resource as audio,
including original gain/headroom composition. Its cache keys include every raw
coordinate, preserving odd/even Low Frequency edits with identical Hz labels.
Word rounding, clipping and live modulation are outside this coefficient curve.
MPC selects its48kHz core and existing host converter when the EQ resource is
installed, including when oscillator resources are absent.

A separate original-block impulse cohort checks the display at all49 plotted
frequencies across neutral, mixed boost/cut and cut settings, with no fitted
gain or alignment. At impulse amplitude0.25FS over4096 samples, maximum error
is0.430764dB against the declared0.5dB bound. The first0.0625FS impulse cohort
exceeded that bound at0.632774dB and remains an unqualified lower-level result;
this is not a claim of amplitude-independent graphical/audio equivalence.
The earlier18dB bell fixture exceeds the original TI2 range; the host curve
check uses its actual16dB endpoint and retains positive/cut response checks.
