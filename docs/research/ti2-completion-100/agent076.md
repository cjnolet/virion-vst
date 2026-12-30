# Investigator076: original cached Wavetable source graph

Actual investigator `/root/agent076_wavetable_source_original`, slot-c,
staged baseline `e8ca13e9984d5f5a0e6e1e665524bba59d8d100a`.

This adds the exact cached model2 Wavetable source boundary and its real
advanced descriptor producer. It does not enable approximate Engine playback
as an original source or remove its existing advanced-model guards. The
published-divider dependency qualification is **pending**. Current original
and native gates deliberately record a temporary development header override.

## Implemented behavior

`ti2_wavetable_word_source.hpp` composes the original model2 graph:

- P59234 produces its increment from actual pitch, rate Y43, unity Y17 and the
  private exponential table. Its extension test, fractional interpolation,
  octave shift and limiting are preserved.
- P5BA4C produces continuous sharpness from the original33-word resource and
  its separate scale word. It retains fractional coordinates and floor transfer.
- P58F5C produces the complete phase vector, initialization and persistent FM
  history. Initial phase consumes the executing DSP's actual Y4A/Y4B pair in
  its original order; no private seed or host clock is introduced.
- P590D3 selects the decoded pitch band, frame, blend and resampling ratio.
  The ratio uses the exact16-step shared raw56 divider, including zero-divisor
  behavior. Missing decoded resources are rejected without creating samples.
- P59121 produces every source sample, including its floor fast path, rounded
  resampling and two-frame mix. The library preserves the original decoded
  samples, bands and relative layout. The caller supplies the actual absolute
  decoded-sample base for scratch publication.

`constructPorts` binds all five actual node constructors to the literal
model2 template567EA/567EF: pitch, sharpness, phase, selector and sampler. Its
13 port addresses and three allocated temporary addresses are explicit. It
preserves the phase constructor's **0x10000** initialization flag, zero phase
and -0x800000 previous-amount marker. A new graph resets its own arguments;
retained graphs and the shared random/cache owners remain independent.

`ti2_advanced_control_descriptors.hpp` implements P566C6..56782 using the
existing canonical part, physical rows, cache, globals and primary scratch.
Both advanced lanes preserve their complete signed modulation sums, current
pitch/rate conversion, wave identity, phase encoding, FM gates, actual source
clears and remaining-ordinary-source count. The model gates are Q16 words;
the special first-lane model is **0x10000**, rather than integer1. `bindVisit`
admits the actual0x20000 Wavetable lane and binds its prepared descriptor bank.
The cache identity limit follows original5FC06; it is not a native wave clamp.

## Ownership and memory

The public graph does not own another authoritative phase RNG, cache flag,
source-selector E or Y34. Callers share the actual RNG pair and decoded-cache
flag by reference. Y:E remains in `primary_word::Globals`; Y34 remains in
`primary_control::Scratch`. The additional `Shared` view carries the other
observed Y35..3B, X0E/F, Y:F and Y58EE9 words for that executing DSP.

The fast sampler preloads **one** phase word after the vector. Its final L0E
contains that neighbor's coordinate, while L0F retains the last in-vector
coordinate. The blend sampler preloads **two** post-vector phase words and
publishes their ratio-shaped fractions into Y3A/B. Callers must supply both
actual neighboring words. A missing tail is rejected; neither zero padding nor
an implicit repeated sample is substituted.

The result publishes the generated phase prefix as well as the increment,
sharpness, selector controls and source output. A complete graph owner can
publish those prefixes into their actual node buffers with the surrounding
transaction. Unwritten result/output tails are preserved. Rejection leaves
graph history, RNG, cache flags, shared scratch and caller outputs unchanged.
Processing allocates nothing, adds no buffering latency and performs no I/O.
Original vector geometry is explicit, with power-of-two spans2–512; it is not
inferred from host blocks.

## Qualification

The maintained `research/check_wavetable_word_source.py` uses genuine-MMU
original interpreter execution. Its generated cohort and its separately
identified24 actual two-DSP44.1/48kHz rate contexts each pass under O2 and
UBSan. Every cohort/build checks:

| Checked words | Count |
| --- | ---: |
| Phase and source audio | 2,862,800 (1,431,400 each) |
| Pitch/sharpness/selector outputs | 76,800 |
| Shared scratch, RNG, flags and phase history | 243,200 |
| Constructor argument words | 118,784 |
| Advanced descriptor/canonical-owner words | 4,849,664 |

All100 actual decoded wave identities are exercised with retained states,
fractional controls, FM modes and spans2–512. The descriptor cohort contains
65,536 signed contexts. Original stderr is empty, every single-DSP oracle
reports exactly one genuine mapping, and all runs have zero emulator faults.
The live capture separately requires two genuine mappings and finite audible
output at each rate. Its words and wave resources remain private.

Portable native tests use a clearly labeled synthetic resource. A separate
native mode loads the actual decoded wave and extracted control resources.
Both pass O2/UBSan for model admission, bounds, retained/copy/in-place behavior,
shared RNG order, reset, output tails, failure atomicity and zero allocations.
The existing Makefile control-test wildcard includes the new native test.

The current receipt explicitly records **pending published-divider
qualification**. Its shared development header is not a published immutable
consumer pin. Root must publish/pin the shared divider and rerun the maintained
checker without `--development-include` before promoting that claim.

## Retained failures and remaining work

Private receipts retain the signed cache-flag masking failure, the incorrect
integer1 model-gate hypothesis, the boolean constructor-flag hypothesis, the
incorrect second fast-sampler neighbor hypothesis and diagnostic-adapter
bookkeeping failures. They were corrected without changing thresholds or
substituting algorithms. A compact failure recipe records the rejected
mutations; disposable binaries, seeds and disassemblies are removed.

The ordinary P72F frontend still rejects advanced selection. Its common
prelude must be connected to this exact P566C6 boundary at the real service
phase, followed by the actual P70C/P60A continuation when applicable. The
automatic graph compiler, decoded-cache miss/loading/allocation service,
resource retirement, physical node-buffer publication and complete voice/
quality/Unison orchestration remain integration dependencies. This boundary
requires an already decoded actual cache entry and its actual flag; it never
claims a cache miss succeeded.

Wave PWM, HyperSaw, Grain and Formant are separate source templates and remain
separate work. No complete-preset, hardware, ARM, CPU or normal MPC playback
parity follows from these component gates. No Engine, Effects, parameter
schema, wrapper, install, device or signing configuration is changed here.
