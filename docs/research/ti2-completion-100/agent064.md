# Agent064: original Character Stereo Widener7

Investigator `/root/agent064_character_widener`, exclusive slot-b, baseline
staged tree `52b33a39852650497d374795c36b7d5cf48cda77`.
This implements the actual P5DF3A word graph and explicit word-output admission.
It does not establish complete normal renderer or preset sound parity.

The original graph first limits the sum of left and right inputs. Four parallel
bandpass sections filter that sum: one ordinary P596A1 section followed by three
P5976F accumulating sections. Their frequencies come from the continuous Tune
multiply/add and three successive original constant additions. All four use the
original fixed resonance; their numerator Shape alternates Amount and its
negative. P595BD/P59606 generates every coefficient from the authenticated private
frequency/resonance tables and actual rate word. No coefficient grid is sampled.
The resulting shared filtered sum is added to left and subtracted from right
through the two original gain-add nodes, including their sentinel, interpolation,
rounding and saturation behavior. The stereo-sum and individual branch limiting
boundaries are preserved. There is no oscillator, delay or conditional guard in
this template; original filter histories continue through Amount0 and silence.

The processor composes the already qualified denominator, ordinary biquad,
accumulating biquad and gain-add schedules. Generic fixed arithmetic comes from
pinned DSP Lab69f0dfb. The alternating negative numerator is not a negative
resonance coordinate. An initial checker exposed that distinction at the second
coefficient node; the failed hypothesis is retained privately.

`character_widener::Resources` has a bounded exact-size parser for the nested
private denominator resource and five original scalar controls. Parsing checks
structure and word domains; provenance comes from the SHA-authenticated extractor,
which additionally verifies registration, all four ports, complete node/argument
sequence and termination. The parser is not an authenticity claim for arbitrary
caller-created bytes. No firmware, lookup surface, resource payload or disassembly
is included in the patch.

`Graph::construct` clears the original filter histories and restores gain
sentinels. `begin` accepts explicit even original vectors2..128 and gain shifts;
coefficients remain immutable within a vector. Updates retain all histories and
copies preserve independent continuation. Failed calls consume no state. There
is no allocation, I/O, lock or added buffering latency. Actual selector/program
receive events construct successor owners; retaining old active owners remains
the existing lifecycle/renderer caller's responsibility.

Word-output Resources/Setup/Visit now carry `characterWidener` explicitly.
Admission requires selector7's nonempty P5DF3A body, private resources, matching
44.1/48k rate context and valid actual raw X566A7/A8 controls. Every visit requires
those controls. Processing occurs after the common gain/highpass and before the
existing program tail/POSTMIX. State is staged and published only after the whole
output transaction succeeds. Unsupported selectors still reject explicitly.
The previously qualified raw225/226 receivers already store these same full
positive24bit controls; this delivery does not invent another receiver policy.

Optimized and UBSan original-instruction runs each pass with one genuine MMU
mapping and no emulator diagnostics:

- 25,941 dirty-storage constructor words, including original argument arity.
- 32,768 retained vectors, lengths2/4/16/64/128, two original rate words and all
 four independent corresponding-channel input/output alias layouts.
- 32,768 complete128×128 integer Amount/Tune combinations across both rates and
 262,140 high fractional coordinates, independently exercising each axis at each
 rate, in addition to seeded full-range continuous vector controls.
- 6,553,520 coefficient words,393,216 upstream control words,2,804,728 audio words
 and786,432 retained history words; maximum word error0.

Audio cases include signed24 rails/random inputs, zero input, mono and opposite
stereo controls, Amount0 transitions and tails. Native optimized/UBSan checks pass
resource/header/length rejection, zero-Amount fresh identity, lifecycle/copy,
invalid-control/sample rollback, late POSTMIX rejection and retry, missing visit
controls and zero allocations across continued word-output visits. Six mutated
graph registration/port/node/control/callback/termination inputs reject. Existing
fixed Character graph/runtime, Analog Boost, Ring, Frequency Shifter, Vowel and
word-output native suites pass in both modes.

Reproduce using the pinned experiment interpreter:

```sh
python research/check_character_widener.py --firmware /private/TI2.bin \
  --original-source /private/gearmulator --original-build /private/reference \
  --output /private/fresh-receipt.json
```

Repeat with `--ubsan`. The maintained driver uses DSP Lab workspaces and records
source/library/resource/binary hashes. Reports retain scalar evidence and failed
setup/test hypotheses; all original resources, seeds, programs and binaries are
disposable. One interrupted build left an owned workspace; its resource hash and
exact file inventory were verified before removal, with a cleanup receipt. Private
recovery disassembly and Python caches owned by this task were removed. Original
firmware/source libraries and the parent campaign fixtures remain untouched.

The [public scalar receipt](../../validation/ti2-completion-100-agent064.json)
qualifies this component/word-output boundary. Complete Engine dispatcher, normal
renderer, whole-preset audio, ARM/device performance and host qualification remain
separate work. No commit, push, installation, device operation or dependency
change was performed.
