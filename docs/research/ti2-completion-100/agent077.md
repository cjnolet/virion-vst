# Investigator077: literal MAIN EQ and Phaser

The previously omitted MAIN descriptor at P5654E executes56388/5638E between
selected Distortion and selected Chorus. Its actual order is Vocoder51161,
EQ50773 and Phaser509D6. This implementation recovers the two required stages
and accepts Vocoder only when the supplied original X(PART+93) is zero, or
when its explicitly supplied original Y116 is zero. An unknown Y116 does not
establish inactivity when X93 is nonzero.

`ti2_classic_eq_phaser_word.hpp` retains the actual shared PART X/Y37–50 cells,
coefficient scratch, filter histories, Phaser phase43–45 and descriptor46–48.
EQ executes its original mid/low/high order, pairwise interpolation, gain
scratch, zero-gain branches and signed fixed-point transfers. The raw219
receiver still stores X3D; the actual normal EQ entry calls the literal507AE
middle coefficient body. Phaser retains all six stage choices, highpass,
wet/dry and feedback laws, LFO state, 48 physical history words, Y:C00 scratch,
allocation budget and request count. Its two-header/48-payload allocation
preserves reused payload instead of clearing it. Caller-owned resource-manager
changes, allocation chain and physical stores remain deferred until success.

Fifteen authenticated receiver bindings and the original EQ/Phaser constructors
update the caller's existing authoritative `PartSnapshot`. The component uses
the published034a2c5 DSP Lab kernels for exact fixed-point arithmetic,
interpolation, addressing and bounded write journals. There is no fitted
coefficient surface or substitute effect.

The explicit word-output API requires either a restored owner with an actual
context or an explicit checked immediate-null observation. It visits this
literal stage before Chorus and highpass. Phaser stores forward to later
Delay/Reverb/Raw511 readers; publication follows successful POSTMIX. Failed
late visits preserve audio, canonical heap and retained PART history. Copies
discard pending journals while retaining committed state. Borrowed journal
pointers are cleared from returned contexts.

## Qualification

The maintained entry point is `research/check_classic_eq_phaser_word.py`.
Use the owned firmware with `--firmware`, the existing OsTIrus/gearmulator
checkout with `--original-source`, its reference build with `--original-build`,
the recorded two-DSP context directory with `--live-context-directory`, a fresh
`--output`, and optionally `--ubsan`. The checker requires genuine MMU setup,
zero emulator faults, empty stderr, exact unfitted words and stable source.
Recorded rate/noise words are combined with declared generated PART, scratch,
heap and vector geometry; they are not a full live-preset capture.

Both optimized and UBSan cohorts pass these exact comparisons:

| Mode | Generated contexts | Recorded two-DSP contexts |
| --- | ---: | ---: |
| EQ audio/history/scratch |929,792 |929,792 |
| Phaser audio/history/scratch |2,217,600 |17,740,800 |
| Receivers and constructors |224,133,120 |510,394,368 |
| Allocation and canonical heap |4,668,758 |4,668,758 |
| Literal Vocoder-null→EQ→Phaser body |4,668,758 |4,668,758 |

The native cohort covers14 affected suites plus authenticated private-resource
mode, explicit null rejection, shared PART ownership, allocation publication,
retained programs, copies, late rollback/retry, a discriminating direct
Phaser→Raw511 heap alias, and zero processing allocations.

Initial failed hypotheses remain in private scalar receipts: EQ MIN/scale-bit
and coefficient grouping, reversed Phaser phase/descriptor banks, negative
shape address extension, an invalid unbounded scheduler join, allocation
descriptor geometry, a non-discriminating alias fixture, and a sandbox MMU
fallback rejected by the checker. These attempts were corrected using actual
instruction/state observations; acceptance thresholds were unchanged.

Full ordinary MIDI playback, automatic resource publication and scheduling,
complete preset equivalence, and hardware qualification remain separate work.
This component adds no host latency or processing allocation. Private firmware,
table payloads and disassembly are excluded from the maintained patch.
