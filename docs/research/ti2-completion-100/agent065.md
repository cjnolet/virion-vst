# Agent065: exact Character8 Speaker Cabinet

Actual investigator `/root/agent065_character_cabinet`, isolated slot-c,
starting at staged tree `52b33a39852650497d374795c36b7d5cf48cda77`.
This implements the original word-domain graph and its explicit word-output
admission. Automatic imported playback and complete Single-mode parity remain
separate work.

The authenticated TI2 firmware selects Speaker Cabinet at Character selector8,
wrapper P5DF86, template P5DF8C. Amount and Tune are live positive signed24
receiver words, including values above authored127. Amount is interpolated
then split by P5BBCC into two complementary signed filter shapes. Tune moves
only the second band's frequency. Two original P595BD/P59606 coefficient
visits drive parallel stereo bandpasses: ordinary P596A1 first, then P5976F
adds the second band into that intermediate buffer. The additive kernel retains
preceding b1/b2 at the first two vector samples, limits filter feedback separately
from the final sum and rounds the wide filtered result before that addition.
The final P5AF96 gain node uses its original preceding-target sentinel, vector
ramp and output shift2, including its distinct first-sample arithmetic.
There is no cabinet IR, invented EQ, nonlinear saturation stage or approximation.

`ti2_character_cabinet.hpp` composes the existing original Vowel additive
consumer, DSP Lab fixed filters/interpolation/integer transfers and Character
GainVector. Its private resource includes authenticated denominator tables,
rate words and seven original scalar inputs. Parsing rejects malformed headers,
inner resources and truncated/trailing data. Setup/resource operations remain
outside processing. Graph construction is explicit; live control visits retain
all histories. Cabinet has no Amount0 bypass guard in its actual template, so
Amount0 continues its original filters and tails.

Word-output Resources/Setup/Visit now carry optional typed Cabinet resources
and actual Amount/Tune cells. Admission requires selector8, a matching actual
rate and valid controls; bindPlan accepts its actual registered body. Runtime
processes Cabinet after MAIN's established highpass/common-gain/post-watch
order, before POSTMIX, and stages all graph/output state until the complete
transaction succeeds. It chooses no allocator, event cadence or host clock.

The original O2 and UBSan instruction differential each passes:

| Cohort | Compared population |
|---|---:|
| Persistent graph visits, all four stereo input/output alias layouts |32,768|
| Independent exhaustive high-fraction Amount/Tune contexts, both rates |262,140|
| Control words |1,179,632|
| Coefficient words |2,949,080|
| Audio words |2,804,728|
| Retained history words |720,896|
| Constructor words over dirty storage |19,456|

Maximum word error is0 throughout. Seed650065 freezes synthetic cases. Vectors
2/4/16/64/128, offsets0..6, silence, retained live edits, alternating Amount0/max,
reconstruction and both authentic44.1/48 rate words are included. Sixteen
pre-existing actual two-DSP rate-context observations independently agree with
the consumed rate-table rows. These are instruction executions with actual
context seeds, not a new complete two-DSP renderer or hardware capture. Each
qualified process has one successful genuine MMU setup and empty stderr.

Eight native suites pass O2 and UBSan: Cabinet, Character graph/runtime,
Vowel, Ring, Frequency Shifter, Analog Boost and word output. Cabinet checks
actual private resources and MAIN binding, invalid controls and active vectors,
value-copy ownership, invalid second-channel input, late POSTMIX rollback/retry
and1024 allocation-tracked live-control transactions with zero allocations.
The existing unsupported-selector test now requires missingResource for8.

`research/check_character_cabinet.py` reproduces the complete gate using
`--firmware`, `--original-source`, `--original-build`, `--output`, optional
`--ubsan`, and the campaign's `--live-context-directory`. Root must register
`tests/ti2_character_cabinet_test.cpp` with `tests/allocation_probe.cpp` in the
completion native gate. The scalar [receipt](../../validation/ti2-completion-100-agent065.json)
records hashes and separate original/native gates.

Retained failures include the initial shifted-gain checker descriptor placing
its history after the shift argument, an invalid sandbox MMU run, a missing
Cabinet member declaration and the old selector8 unsupported expectation.
Correcting those harness/integration issues required no arithmetic fitting or
threshold change. The initial1-second setup timeout was unqualified.
DSP Lab workspaces remove binaries, resources, seeds and temporary build output;
raw disassembly/dumps are removed after saving their reproducible recovery
recipe and scalar outcomes. No original bytes/audio are shipped. No commits,
pushes, dependency changes, installation or device operations occurred.
