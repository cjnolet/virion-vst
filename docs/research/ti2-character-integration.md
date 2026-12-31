# Native Character controls and processing

The native bus now dispatches all nine original Character selectors. This closes
the Type/Amount/Tune processor-routing gap; overall TI2 control mapping and
complete playback parity remain incomplete.

| Original282 | Processor | Amount225 / Tune226 |
| --- | --- | --- |
| 0 | Analog Boost | Original continuous coefficient owner |
| 1 | Vintage1 | Not read by fixed graph |
| 2 | Vintage2 | Not read by fixed graph |
| 3 | Vintage3 | Authenticated empty original graph |
| 4 | Pad Opener | Not read by fixed graph |
| 5 | Lead Enhancer | Not read by fixed graph |
| 6 | Bass Enhancer | Not read by fixed graph |
| 7 | Stereo Widener | Original controls and four parallel bandpasses |
| 8 | Speaker Cabinet | Original controls, parallel bandpasses and gain |

## Native integration contract

`ti2_character_bus.hpp` composes recovered signed24/Q22 kernels, fixed banks,
Widener, Cabinet and Analog Boost. It runs after the native part delay/reverb
section and before optional expanded Atomizer processing. The expanded generic
Character processor is disabled for native raw controls. The retained software
Character bypass cannot replace any original selector with dry audio.

The native adapter services continuous64-frame vectors. Amount/Tune edits latch
at that boundary without discarding histories. Fixed graphs ignore both axes.
A selector change finishes the current vector, constructs fresh kernel histories
at the next boundary and starts the selected graph. Panic/reset reconstructs on
the next service. Copies retain independent state, processing allocates nothing,
and callback partitioning does not change the declared native clock.

This selector replacement policy is a native adapter policy. It does not recover
original selector/program successor ownership, queues, service epochs, dynamic
coefficient-table epochs, fades, retirement or full MAIN lifecycle. The float to
word boundary is likewise explicit; no original whole-engine equivalence follows.

## Private resource and admission

`ti2-character.bin` v1 is a22773-byte bounded bundle of Analog Boost resources,
original-instruction-generated fixed banks for44100/48000, Widener/Cabinet
resources and the authenticated empty Vintage3 graph. The extractor authenticates
the decoded TI2 OS5.1.7 command stream and both original coefficient-bank hashes.
No firmware-derived data is distributed. Runtime format validation checks each
component, shared denominator/rate consistency and the empty graph predicate;
format validity alone does not authenticate provenance.

MPC, desktop and `render-sequence --ti2-character` load the bundle. MPC and
desktop select their48kHz core when it is present. The standalone Analog Boost
word resource remains supported for selector0. The earlier 21,634-byte
fixed/Widener/Cabinet bundle is also accepted for selectors1,2,4,5,6,7,8,
even at Amount0. It supplies actual recovered resources directly to the same
native kernels; no absent Analog Boost data or empty-graph descriptor is
synthesized. Native Vintage3 requires the complete bundle's authenticated empty
graph. Legacy portable Character state retains the earlier component adapter;
that adapter is disabled for native raw controls, so neither it nor expanded
generic Character can duplicate the native bus. Missing/malformed resources, unsupported rates,
research topology and unsupported original selectors reject native patches
atomically. Direct Effects callers fail closed rather than entering a generic
processor. Resource removal cannot discard a selected or started native owner.
Fresh Analog Boost Amount0 preserves the exact floating dry null without a
resource; Vintage3 requires authentication and then preserves an exact null.

## Parameter and state contract

Type retains its published MPC identity and edits0–8 at original282. Amount/Tune
retain raw0–127 at225/226, existing aliases and Soft Knob assignments. No fields
or host slots were added by the Character follow-up. The merged 0.1.44 editor
retains all6516 canonical records,1062 native fields and2084 compact host slots
from current main, including its new filter-slope, EQ-band and editor state. Live Type edits mirror282 only when
original provenance exists. Queued choices project the same byte into saved
state before audio processing. Bulk restore never repairs an unknown282 into
Cabinet; it remains rejected until an actual valid edit.

Older physical Amount/Tune carriers remain state migration carriers. They cannot
replace authoritative raw controls or select generic native substitutes. Old
normalized automation may need remapping, as authorized for native coordinates.

## Verification and remaining scope

The integration tests exercise all9 selectors at both native rates, all128
values of both axes, ordinary/expanded and authored/imported routes, ordering
with chorus/delay/reverb, stale physical carriers, ignored bypass, no allocation,
copy/reset, boundary changes, exact empty/dry nulls, resource/profile/rate guards,
worker-bank provisioning, state recall and callback splitting. Tests run against
public synthetic routing fixtures and separately against the private bundle.

Original-instruction differentials check fixed constructors/gain/stereo graphs
with each actual rate bank, plus Widener and Cabinet coefficients, audio and
histories. Their MMU/fault gate must pass; a sandbox run without shared-memory
mapping is retained as unqualified evidence despite its arithmetic pass. No
fitted gain, output normalization or acceptance threshold was introduced.

The full ordinary/expanded engine waveform comparison remains unqualified:
the prior dry paths already differ with Analog Boost disabled. Within-profile
callback equivalence is a separate passing contract. Universal desktop host
checks cover the existing core/EQ descriptors and the packaged resource loader;
they do not create new Character descriptors or qualify the full EDM catalog.
Original source/voice scheduling, Envelope3/4, original post-effects Patch Volume
and the other frontend/processor gaps remain open in the mapping audit.


## Main merge validation

The combined source preserves the0.1.44 editor, parameter catalog, compact aliases,
filter-slope and per-band EQ behavior, and Settings count of enabled switches.
That Settings readout describes stored On switches; it is not a native DSP
admission measurement. Both Character resource formats have loader/processing
coverage, and native software-bypass state remains inert. The focused MPC skin
check verifies those semantics through the actual physical host aliases.
The [merged validation record](../validation/ti2-native-character-main-merge.json)
records the exact combined source and separates retained component-original
comparisons from fresh native/wrapper/CLI/desktop checks. Full TI2 mapping is
still incomplete; the strict audit gate remains failing.
