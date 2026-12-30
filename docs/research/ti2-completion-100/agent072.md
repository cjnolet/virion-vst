# Investigator072: six nested distortion graphs

Implemented original MAIN table56B39 selectors20–25 through the explicit typed
word-output boundary. Their outer body is56C09; table56B54 dispatches flagged
nested graph constructors, rather than six interchangeable waveshapers.

| Selector | Nested program | Nonlinear kernel | Record |
| --- | --- | --- | --- |
|20 Mint|5560F|5BD34|55860|
|21 Curry|55661|5BD34|55860|
|22 Saffron|556B0|5BD34|55860|
|23 Onion|5570C|5BD94|5BCA7|
|24 Pepper|55777|5BD94|5BCA7|
|25 Chili|557C1|5BD94|5BCA7|

The new `ti2_distortion_spice_word.hpp` and
`ti2_distortion_spice_graph.hpp` recover the original control-table interpolation,
separate drive/tone axes, nested5AC7A treble producers, first-order low/high-pass
producers, Pepper's denominator/band-pass producer, exponential drive/gain
producer and distinct nonlinear records. Each graph preserves its actual stage
order. Saffron and Onion retain parallel first-order branches with59587 additive destinations, including separately limited
filtered feedback and still-wide rounded output addition. Scaled first-order
stages retain only their two original history words. Pepper retains its own
biquad histories. Outer56C09 retains separate wet/dry gain histories, highcut
cooldown and highcut histories; its nested graph runs on every active prefix.

All six graphs own private histories. They never initialize or consume retained
legacy PART X35/Y35/X36/Y36. Typed rendering stages every graph update until
successful POSTMIX, runs distortion after Filter Bank and before HP, and preserves
copy, failure/retry, dormant-prefix and interleaved-owner behavior. Rendering
allocates no memory and adds no buffering or sample latency. There is no Engine,
effects, schema, Makefile, installation or publication change.

## Actual memory and callback ownership

The private resource includes actual Y555FF..Y55862 and the5BCA7 record, with an
explicit initialized mask. Nonlinear center/slope and all lookup cells are read
from the resource supplied for that visit; unknown addressed cells reject the
vector without changing caller audio or graph state. A visit can override the
setup resource through `spiceDistortionResources`. Source words expose actual
Y16, Y17, X1FA8, unity and rateY43; none is inferred from a nominal rate or panel
label.

Read-only two-DSP snapshots cover76 core/epochs across44.1/48kHz and requested
selector/drive edits. All612 neighborhood and3 Wide-record words matched their
loader sources in every observation. Actual callbackY16 was1 throughout. This
observational result does not certify universal immutability or turn a random
DSP-thread PART snapshot into selected-route receiver readback. The actual
resource epoch and receiver scheduling remain explicit caller responsibilities.

An early fixture usedY16=0. It matched original arithmetic at that raw context,
but it was not the observed callback setup. The final cohort uses actualY16=1.
The initial decimal disassembler-address mistake, compiler diagnostic, unmatched
native downstream-history fixture, stale renamed provenance entry and synthetic
zero-address record failure are retained privately with their corrections.

## Qualification

[Scalar validation](../../validation/ti2-completion-100-agent072.json) records
published DSP Lab034a2c5, O2 and O2+UBSan checks. Each original run uses genuine
MMU mapping, zero emulator faults and empty stderr. Per build:

- 24,576 continuous inner and outer vectors;6,291,456 compared audio words.
- 393,216 additional producer contexts, covering every65,536 fractional word
  on both control axes for each of the six selectors.
- 5,275,648 coefficient/control words and626,688 lookup words.
- 1,105,920 retained-state words and31,744 constructor words over dirty storage.
- Maximum compared word error0.

The original cohort includes full signed controls/audio, fractional lookups,
actual rate words, silence, Mix0, wet-threshold boundaries, cooldown cancellation,
changing coefficient histories, alias/separate nonlinear destinations and
continued graph visits. It checks actual first-order/additive/biquad constructors,
original highcut coefficient producers and original gate routes. The native
suite checks typed plan/body admission, nontrivial before-HP composition,
resource copies/overrides, invalid/missing resource rollback, late POSTMIX
failure/retry, copied/interleaved owners, unchanged canonical PART histories,
dormant prefixes and zero render allocation. Existing word-output and primary
classic distortion native suites pass in both builds.

The new `ti2_control_distortion_spice_test.cpp` runs without arguments using
synthetic contract resources through the existing Makefile control-test wildcard.
Its separate three-argument mode uses private spice/control/MAIN-plan resources.
This qualifies explicit components and typed admission, not automatic receiver
publication, full presets, host/device behavior, listening acceptance or CPU.

## Reproduction and cleanup

Use the published034a2c5 interpreter with
`research/capture_distortion_spice_context.py`,
`research/extract_distortion_spice_word.py` and
`research/check_distortion_spice_word.py`. The checker requires an actual
`--live-context FILE --epoch N --core N`; `--ubsan` enables the sanitizer build.
Private final receipts, actual snapshots, failed-attempt notes and regeneration
recipes are retained under `private/ti2-completion-100/agent072/` at the campaign
root. Generated binaries, objects, seeds and temporary disassembly used DSP Lab
workspaces and were removed. Duplicate context logs were consolidated into
retained JSON snapshots plus hashes. No audio is retained.
