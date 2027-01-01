# Triangle-envelope value law and optional curve resource

The original Triangle callback has separate A/B returns and a contour-dependent equality path. Envelope mode selects B. Native fixed-target LFO carriers retain their existing doubled scale (2B); matrix and assigned notifications clear the original nine low source bits. Unipolar aliases apply the original saturated +0.5 transformation before notification masking. The correction preserves existing native phase/rate, linked state, fade and completed-entry ownership. It does not establish complete original clock/fade or full-preset parity.

The exact value law requires the original110-word LFO curve. The oscillator65-word exponential table is not interchangeable. Optional `VirionEnvelopeTables 5 37` retains all version4 core sections and adds `lfoExponential` followed by110 signed24 decimal words. Versions1–4 retain their previous behavior; new structure fields follow the existing aggregate prefix. The wrapper's `--ti2-envelope` argument is unchanged and no new UI/automation parameters are introduced.

Prepare a private version5 resource from an existing version4 file and the authenticated local loader stream:

```sh
python research/upgrade_lfo_envelope_tables.py /path/to/command.words /path/to/ti2-envelope-v4.tables /private/path/to/ti2-envelope-v5.tables
```

Run this from the checkout using its pinned DSP Lab environment. The script uses maintained sibling research adapters `reconstruct_dsp.py` and `extract_lfo_word_resources.py`, both tracked in the native baseline; it does not search other checkouts or run firmware. The resulting file and curve remain private. Existing core bytes, apart from the header version digit, must be identical. `CurrentMain-LfoV5` denotes the separate eleven-resource cohort with only this envelope file upgraded; historical `CurrentMain11` hashes remain unchanged.

The new value branch requires a TI2 oscillator-mix patch, TI modulation enabled, Triangle envelope, the optional curve resource, and zero dynamic contour offset. Other clock/keyfollow/trigger/mono/fade/fixed-target settings preserve their existing owners. Dynamic contour’s retained notification history remains a declared gap; its existing native path is retained while that separate mapping is investigated.

`make test-lfo-triangle-envelope` exercises authored resources only: curve/equality endpoints, version4/5 and malformed/atomic parsing, source-domain and alias separation, 104 public-engine lifecycle/partition cases (including both LFO1 main/alias section22 and assigned section22 routes), zero allocations and reset. It requires no firmware, reference audio or external preset list. Full private given-word/original and external-source-configuration cohorts remain separate fidelity evidence. No hardware performance or full-preset parity follows from these checks.

The qualified LFO1 Triangle-envelope section22 main-source and assigned routes use the same0.5 Q23 conversion as LFO2; unipolar aliases already carry Q23 scale and keep unity conversion. Qualified direct main/alias section22 depth127 expands to Q23 maximum, matching the existing assigned setter endpoint. Outside this exact value-law profile, all prior receiver scales/endpoints are retained.

Three further receiver corrections remain separate from the producer law.
At the guarded native 48 kHz wavetable endpoint, destination 73 converts main
carriers by 64/127 and aliases by 128/127 to the original raw-index coordinate.
At the raw EQ endpoint, destination 118 uses half-scale main notifications and
unity aliases. A single static-depth writer floors its canonical MAC delta
before power-of-two normalization. Fresh Q16 word publication is exact in
884,736 supplied-word cases; retained attach/replacement history has 256
differences bounded to [-1,0] words and is not claimed exact. Multiple or
dynamic-depth 118 writers retain the unit-correct real-product fallback.

Fixed LFO2 cutoff depths 54/55 use the existing signed nonlinear depth curve,
not a linear depth fraction. The conversion is applied only to qualified
Triangle-envelope classical-filter paths with static depth; Analog Filter 1
and Rectifier retain their independently qualified paths. The given-word
native cutoff join matches 165,888 canonical stage words across eight
classical structural profiles. This supplies no proof of the live ED209
source clock, service history or complete audio parity.

Maintained resource-free regressions cover the actual Engine and receiver
joins, old-implementation failures, positive endpoints, dynamic/multiple-writer
fallbacks, outside guards and processing allocations. Full-patch level and
clipping outcomes remain separately measured in the cascade report.
