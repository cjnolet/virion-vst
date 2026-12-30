# Internal-noise FM original source composition

The explicit ordinary primary-source path now implements callback `P6BC` and
its internal-noise FM vector instructions. This includes `P8AA`'s unconditional
`P4FE33` shared colored-noise preparation before `P566C6`, the original halved
FM amount and literal noise-buffer address, and the source-selector register
write from the lowpass coefficient prefix. No independent random generator or
substituted oscillator supplies this modulation.

`primary_control::NoisePreparation` borrows the actual shared noise owner,
authenticated noise resources, the voice's canonical expanded row and the
original scratch cells. The frontend requires the published current noise word
to agree with that owner. The canonical `primary_control::process` verifies the
same expanded row is used by both the voice and noise filter, stages noise,
physical/source/quality/cache owners, and commits them together after successful
vector production. A missing later vector resource preserves all those owners.
The lower-level source API accepts an immutable explicit `NoiseInput` view;
missing, aliased or invalid required noise words reject before publication.

`research/check_primary_coupled_source.py --noise-fm --sanitize-original`
executes the original firmware frontend and continued source instructions.
Optimized and UBSan runs each pass 16,384 continued frontend/source visits with
28,180,480 exact compared words, plus 16,384 independently seeded vector visits
with 6,422,528 exact words and 145,527 crossings. Each original process has one
genuine MMU mapping and empty stderr. The existing colored-noise original
qualification was rerun with the newly observed source-selector side effect:
both optimized and sanitizer modes pass all coefficient, filter, receiver,
shared-noise and state comparisons.

Seven native source/noise suites pass optimized and UBSan builds. Canonical
composition coverage now includes internal-noise FM across 64/128/256/512-word
partitions, sync/ring combinations, fractional source controls, both sides of
the noise-color midpoint, expanded-row ownership, late rejection and zero
allocations. Initial legacy assertions expected the previously unsupported
callback to reject as `unsupportedCoupling`; they now require the specific
`noiseUnavailable` result when its canonical inputs are absent. A strict-warning
aggregate-initializer failure was corrected by explicitly default-initializing
the added optional publication field. Failed runs are retained privately.

See the [scalar receipt](../../validation/ti2-completion-100-internal-noise-fm.json).
These checks qualify the explicit component composition. Automatic complete
voice/source dispatch, advanced oscillators, alternate quality paths, full-preset
audio parity and device performance remain outstanding. Completed comparison
workspaces were removed; the private firmware and regeneration recipes remain.
