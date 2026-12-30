# Agent038 — original ordinary filter coefficient owner

Actual investigator `/root/agent038_filter_coefficient_owner`, exclusive slot-c,
staged baseline `d09f7f0fbf7d45b8ef4117f07b4deb260eff4015`. Six new owned files
only. No Engine, Patch, existing filter/effects, schema, wrapper, Makefile,
shared DSP, installation or device changes. Single internal synthesis only;
Multi and external audio remain excluded.

`ti2_filter_coefficient_owner.hpp` supplies the actual ordinary P938/P98D
control/coefficient producer through A05, its four shape callbacks and A2D's
source continuation boundary. It also implements P4FE9A filter initialization.
This is an executed original component and routing composition, not a completed
automatic original voice or full-preset audio claim.

## Literal input and output ownership

`Inputs` retains distinct physical X2F, global Y8/YB/YC, rate X484B7,
part X−A/14/15/18/1A/1B/1C/1D/1E/26, part-target Y14/15/18/1A/1B/1C,
Y2-linked scale/offset pairs, original X48163 gate and original Y:E.
Descriptor coordinates remain actual part X1F/20/21/22 and owner Y1F/20/21.
These are dispatched original words and pointers, not normalized native knobs,
Hertz/Q values, guessed matrix outputs or values inferred from native audio.
All scalar input words must be signed24. The caller supplies authenticated,
validated private `FilterTables` and the three original X/Y mix profiles
B3A/B3D/B40; no resource contents are embedded.

`produce(tables, profiles, inputs, false)` runs F1. Then
`produce(tables, profiles, inputs, true, &first.output)` runs F2 using the actual
first result. Each result contains cutoff, resonance, gain, Y:E stage gain,
actual shape/source callback and five coefficients in B30..B34 consumption
order. `source` is the F2 Y46ACE value; F1 does not claim to update that cell.
The original F1 and F2 state owners remain separate. No mutable native history,
resource table, input object or graph is modified by coefficient production.

P938 preserves the saturated first envelope product before the following
scale/offset MAC, both keytracking MACs, LFO product and rate contribution.
Clamping the cutoff carrier earlier changes its result. Resonance combines
original velocity and LFO terms before its nonnegative transfer. Serial6 scales
its stored resonance separately from the gain-table coordinate, saves the
actual first-stage gain in Y:E, and uses the original bandpass gain special
case only for the actual 46B0F gain-table pointer.

P98D runs its actual serial near-cutoff correction only for source AF1 and
X48163 zero. It uses the first result's **already scaled** resonance; there is
no second Serial6 scaling. The corrected resonance replaces the Y:E gain
coordinate only when the actual F2 generator is A7F. The mix profile independently
produces Y46ACE and the gain coefficient. Non-AF1 sources retain the additional
original multiply by 7FFFFF before coefficient production. These details cannot
be replaced by a generic crossfade or an extra output gain.

The original A05 generator uses the existing `filterSection` implementation
with admitted original coordinates, not its Hz-based adapter. This campaign
independently qualifies that existing arithmetic for all four original shape
callbacks A58/A6B/A7F/50238. Cutoff must be 0..7935; resonance and gain must be
nonnegative signed24. Unknown generators, source callbacks, gain pointers,
profiles and out-of-domain outputs return explicit failure. In particular
4FFD2 analog dispatch and negative gain are unavailable through this producer;
no nearest native setting or fallback processor is substituted.

## Initialization and service integration

`initialize(InitialState&, Initialization)` executes P4FE9A's literal writes to
expanded **X11..X1E**. Inputs are original registers Y0/Y1, owner Y19/Y22/Y15/Y14,
part X−8/X19 and trigger X49238. Each depth retains its original signed velocity
law. The note difference and keytracking term keep the intermediate transfer
before the doubled keytracking product. Positive triggers clear exactly ten
history cells X15..X1E; zero and negative triggers preserve them. Invalid state
or inputs reject atomically and calls allocate nothing.

This initializer writes X12/X14 offsets, while P938/P98D consume **Y12/Y14**
offsets with X11/X13 scales. Their working-copy/matrix staging is a distinct
original owner; the API does not silently copy X into Y. Agent036 received the
contract directly. Its actual source service can supply global Y8/YB/YC from
`Sources.words7[1]`, `[4]`, `[5]`; original part/expanded descriptors and
working-copy services must supply the remaining words. After production,
agent030's routing callbacks consume these coefficients, the returned first
stage gain and F2 source word, preserving independent physical filter histories.

## Original and native checks

`research/check_filter_coefficient_owner.py` reconstructs the user's loader
using DSP Lab and runs the maintained original-instruction checker. Seed380038,
ordinary SR, one successful MMU mapping, no stderr or emulator fault:

- 65,536 complete original P4FE9A initializations, including signed/zero trigger
  and persistent history cases;
- 32,768 A05 coefficient sets over all four shapes and the admitted cutoff,
  resonance and gain domain;
- 32,768 complete P938 and 32,768 complete P98D ordinary producer visits;
- 2,048 continued F1→F2 vector pairs using those generated coefficients and
  actual source controls, all four routes, even vector lengths4..128, authored
  source words and persistent physical histories within each pair.

All **2,749,568** compared original words match exactly. Continued callbacks
are actual original instructions, not merely a native composition assertion.
Their source/initial history inputs remain explicit interventions; this is not
an original oscillator-to-host full audio capture or automatic graph history
ownership proof. The producer cases vary literal owner inputs and actual
resource rows; they do not claim every possible signed24 tuple was exhausted.

Native O2 warnings-as-errors/pedantic and UBSan tests pass initialization,
conditional history preservation, unsupported gates, all four generated
coefficient/routing compositions and zero allocations. Existing DSP Lab integer
transfers provide widening/floor/saturation; signal topology, coefficient
selection and owner interpretation stay in Virion. The initial checker build
failed signed/unsigned PC comparisons; that failure is retained. A previous
passing coefficient-only run is superseded by the final initializer/continued
source checker, not counted as an additional independent cohort.

Reproduce with the pinned DSP Lab interpreter:

```
python research/check_filter_coefficient_owner.py \
  --command-words /path/private/vti_2/command.words \
  --original-source /path/gearmulator \
  --original-build /path/build/reference \
  --dsp-include /path/dsp_lab/include \
  --output /path/new-receipt.json
```

Loader SHA256:
`1fd456eb3d3f6f9ec3048a68886a84ac1f98a4ef68a9beabbccb36af06f3ae13`.
Private scalar receipts, failed compile diagnostics and native reproducer are
retained in campaign `private/ti2-completion-100/agent038`. DSP Lab workspaces
removed all owned executables, objects and private seed files; cleanup is
verified. No extracted resource words, firmware or audio are tracked.

Remaining integration includes the actual X→Y working-copy/matrix owner,
analog/model-specific generator branches, saturation bodies and routing,
source ingress/cadence, physical/program owners and final Engine admission.
The current native Engine's first-F1 intervention must not be called the full
original final X:C00 source based on this component alone.
