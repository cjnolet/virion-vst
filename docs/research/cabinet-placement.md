# Imported Expanded Cabinet placement

Current local status: the supported placement is integrated into the working
tree with callback-v2/P1/P2. Its public composition regression passes through
the actual Makefile in optimized and sanitized builds. Combined-bank and
release qualification remain separate from the isolated study below.

The isolated [placement candidate](cabinet-placement-candidate.patch) moves the
existing Cabinet operation and widening from before the Expanded wet chain to
after its current Reverb, before the global Character callback. It executes the
same kernel once, preserving controls, admission, counters, histories and reset.
Native-authored, research, ordinary imported and other Character selectors keep
their existing paths. No gain, coefficients, resources or word-runtime bridge
are changed.

The authenticated original loader initializes Reverb's audio pointers to the
same buses that MAIN later supplies to Character. Its output loop mixes through
those pointers. This supports a separate placement correction; it does not prove
all live pointer epochs, the original Cabinet clock or absolute normalization.
Nor does it establish a one-to-one mapping of every current Delay/Reverb stage
to MAIN's later delay caller.

Optimized and sanitizer tests pass 80 cases covering independently discriminating
early/late compositions, exactly-once work, post-insert gain, zero Amount,
enable/selector/Expanded transitions, copy, reset/replay, allocation and finite
boundaries. Twelve opt-out streams retain 1,572,864 exact bytes across both builds.
The first unit fixture failed because imported Reverb Send was requested without
installing a Send curve, producing silence. That failure is retained. The revised
fixture installs explicitly authored synthetic Send data and requires all six
order witnesses to be audible before comparing them. The product patch is
unchanged.

The subsequent twelve native captures first reproduce all six current-source
WAV, raw and full-control anchors before compiling/running six candidates.
Every candidate retains its full controls; CXS SQ2 is a strict whole-audio null.
All [48 regional rows](../validation/cabinet-placement12.csv) are retained.

- VerbPad BC remains WAV/raw exact, including its 16.536 dB full-window deficit.
  Moving Cabinet therefore does not explain this preset's quietness.
- BASE 06 XM and DgtlPlk BC retain exact PCM24 but differ in raw float32. They
  are not complete bit-identical controls.
- Heave HS's absolute full level error improves by 0.030 dB but it gains one
  near-rail observation.
- Shaven's full/held absolute errors worsen by 0.188/0.217 dB while its
  first/tail errors improve by 0.550/0.675 dB.

Static linear processing can commute; absence of an audible difference is not
proof of correct placement. Heave and Shaven have allocated Phaser processing,
and Shaven also has authored Chorus and Delay. Those are connected dependencies
to investigate, not an established first changed stage. The native Cabinet
coefficient/transfer approximation remains a separate question from placement.

The independent audit verifies all twelve receipts, six complete anchors,
candidate controls, the strict null, unchanged inputs and cleanup. All twelve
case workspaces, 36 audio/event paths, renderers and outer build workspace are
removed. No reference audio, device operation, timing, production activation,
main push or installation occurred. Retained original PCM24 levels are scalar
context, not a fresh waveform or spectral comparison.
