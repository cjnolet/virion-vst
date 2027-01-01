# Retain running Classic Chorus history at zero Mix

Imported recovered Classic Chorus incorrectly treated zero Mix as a module
bypass. After the Chorus had started, this erased its ring and phase. The
original allocated-cursor gate continues through LFO and channel processing
at zero wet weight. Its Mix receiver writes dry/wet weights without clearing
allocation, phase or ring state.

The narrow correction changes only the ordinary and Expanded admission
predicates: an already-started recovered Classic Chorus continues processing
at zero Mix. This keeps the hidden input/history available when Mix rises
again. No gain, feedback, delay, waveform, rate, source phase law or parameter
mapping changes. Other Chorus algorithms retain their prior policy.
The [two-predicate patch](classic-chorus-running-zero-candidate.patch) is
relative to the measured R1 source; source hashes are in
[the qualification record](../validation/classic-chorus-running-zero.json).

Cold zero-Mix instances still skip this processing. Explicit Chorus bypass
still clears its state. The existing first-nonzero startup guard is preserved:
the original MAIN caller's pre-note scheduling is a separate unresolved
question. The local allocated-word graph alone does not prove that lifetime.
Continuing an allocated effect can cost work even while its wet output is zero;
there is no CPU or callback-deadline claim from this change.

`tests/imported_classic_chorus_history_test.cpp` uses authored resources and
an analytical one-sample delay, with zero Depth and Feedback. It checks that
input arriving during zero Mix is present on wet re-entry, while cold zero
Mix and explicit bypass do not resurrect history. It covers both effect
profiles, both supported Classic waveforms and 44.1/48 kHz. The preceding
source fails the lost-history assertion; optimized and ASan/UBSan candidate
builds pass all eight profiles. The test is part of the ordinary Makefile
regression gate.

Eight additional pairs use nonzero Depth and Feedback. Mix changes only the
output weights, so wet re-entry must match an otherwise identical continuously
wet instance, including its ring, phase and feedback. These comparisons pass
exactly in optimized and sanitizer builds. A separate negative that retains
the ring but freezes only phase at zero Mix fails this assertion. The
qualified earlier fixture is retained separately in the private evidence;
this extension changes no runtime code or bank-comparison inputs.

The integrated source additionally passes seven optimized regression suites:
173 effect variants, effect bypass/admission, 720 Classic secondary-tap pairs,
24 chain-placement compositions, 49,177 BP composition checks, eight Room
Send-history profiles and the new eight Chorus-history profiles. Bypass,
chain placement and the new history suite also pass under ASan/UBSan.

The [follow-on 300-preset replay](classic-chorus-running-zero-bank300.md)
completes once against the frozen preceding R1 receipts. All 53 prospective
unaffected controls match, and 299 whole outputs remain byte-identical. Only
The Matrix changes. Its full level error improves slightly, held error
worsens by 0.019290 dB and tail error worsens by 1.020485 dB; regional
near-rail counts remain unchanged. The supported history correction stays
available while those connected differences are investigated. There is no
claim that it fixes the remaining static quiet/clipped programs.

The earlier [joint R1 bank report](joint-r1-preset-parity.md) remains a frozen
measurement of the source before this history correction. Both studies
retain all regional regressions, with no normalization or preset exception.

All test executables and workspaces have been removed. Test source, the
specific negative result, compiler/source hashes and concise logs remain.
No firmware, original waveform tables or original audio are embedded in the
test or this report. No installation or hardware qualification occurred.
