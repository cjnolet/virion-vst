# Expanded imported BP VariSlope admission

Expanded imported presets bypassed the BP VariSlope implementation already used
by ordinary imported presets. Their audio instead reached the generic six-stage
Filter Bank approximation. The local correction selects and invokes the existing
imported BP insert in both paths. Its stored Mix is inactive in the original;
Mix zero therefore does not bypass the insert. Native-authored, research and
other Filter Bank selectors keep their existing paths.

This changes admission and composition, with no new gain, fitted coefficients,
resources, preset exceptions or parameter fields. The reused BP response remains
the existing measured approximation, **not** the separately recovered original
word-domain graph.

Seven frozen baseline captures reproduce the prior whole WAV, raw float32 and
18-field controls before seven candidate captures. All five BP presets are
included, together with two unrelated controls. The controls remain exactly
unchanged. All five BP presets have zero near-rail samples before and after.

| Preset | Full level gap before, dB | After, dB |
| --- | ---: | ---: |
| Shaven | −18.454 | −5.443 |
| Plastio | −17.565 | −4.672 |
| Droplet | −14.186 | −7.492 |
| Atom | −17.337 | −9.967 |
| Thalium | +1.707 | −3.750 |

Gaps are native minus the retained original PCM24 regional level, without gain
or alignment fitting. Shaven, Plastio, Droplet and Atom recover a shared source
of excessive attenuation. Thalium's previously dry output becomes too quiet;
its absolute full error worsens by 2.043 dB and held error by 1.915 dB. Correct
insert admission is retained while the existing approximation's controls and
history are investigated. These results do not establish waveform or spectral
parity, and the remaining deficits are not hidden with compensation.

The [28 regional rows](../validation/expanded-bp14-all-regions.csv) retain every
full, first, held and tail result, with raw and PCM24 domains separately labeled.
[Validation](../validation/expanded-bp14.json) binds sources and private receipts.
The subsequent combined-source screen passes all 300 complete WAV, raw float32
and control anchors: 295 unaffected presets match the preceding Classic-corrected
source, and all five BP presets reproduce the targeted results above. It uses
one compiler and 300 captures, with no new reference renders or retries.

The old code fails the independent composition witness. Optimized and sanitizer
candidates each pass 49,177 checks, including actual matrix cutoff, resonance
and slope updates/removal, stored Mix zero, two rates, live edits, enable/disable,
reset, tails and zero tracked realtime allocation. Eight opt-out streams remain
bit-identical. After local integration, the actual Makefile BP regression,
720-pair Classic Chorus regression and 173-variant effects test also pass.

All owned audio, renderer and test workspaces/binaries are removed. One earlier
outer-launcher timeout interrupted compilation before any test binary launched;
that attempt remains recorded separately. No device, timing, main push or
installation acceptance follows from this targeted evaluation.
