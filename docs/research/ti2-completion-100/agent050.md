# Agent050 — continuous Character0 Analog Boost word graph

Implemented the original Analog Boost coefficient producer, raw225/226 receiver
storage, retained stereo word processor and typed word-output/plan admission.
The old48k integer-grid floating `AnalogBoost` helper is unchanged.

The graph is P54E0B guard → P5BA12 tune interpolation → P594A8 unflagged
first-order coefficients → P57C8D amount/tune shape → two P59525 vectors.
The shape uses the private original Y46D4C interpolation neighborhood. The
coefficient generator accepts continuous receiver Q16 values, with original
rounding/floor boundaries and the actual original rate word. No coefficient
snapshot grid, nearest-value interpolation or native floating filter is used.
The shared DSP Lab69f0dfbd2f60086074c1f6837e28a5ae7e06eb76 first-order and
integer/interpolation kernels provide the generic arithmetic.

P54E0B sums current and preceding amount, then stores current amount. Thus an
amount transition to0 processes one trailing vector. A following0 visit skips
coefficients/audio while retaining both channel histories. Returning from0
continues those histories. Zero amount does not reconstruct the graph.
Controls are actual X566A7/A8 receiver values (full positive24bit range
0..0x7FFFFF, including fractional values above127 Q16), not normalized knobs.
Raw225 and226 callbacks copy the incoming Y0 into these cells; the original
part-resolution callbacks still own which original Single part receives it.
The typed owner handles the values once that ownership is already resolved.

`word_output::Resources::analogBoost` carries authenticated private resources;
setup and every selector0 visit require explicit raw controls. Setup verifies
its rate word against the selected44.1/48k resource context. Missing resources,
unknown rate context, invalid controls and an empty/incorrect selector0 body
are rejected. Mutable state is copied and published only after the complete
existing output visit succeeds. Graph instances retain independent histories.
The plan adapter admits the actual nonempty57CDF body and literal stereo ports.
Selectors3/7/8 remain unsupported here.

Qualification: `research/check_analog_boost_word.py` runs native optimized,
UBSan, existing word-output integration and the original interpreter checker.
The final valid-MMU optimized and UBSan runs each compared302,140 coefficient
cases (all128×128 integer settings, continuous values, every0x7F0001..0x7FFFFF
coordinate independently on both axes and both rate words),1,208,560 coefficient
words,133,118 raw receiver stores (including every high fractional coordinate),
and1,089,536 retained stereo vector/state/guard words across8,192 visits.
High fractional amounts/tunes also appear in retained live vector sequences,
including zero transitions. Maximum word error was0 in both modes. UBSan
reported no shape/index boundary defects; native owner/runtime allocation
checks passed. Existing word-output regression passed with selector0 plan
admission and explicit resource requirements.

The original vector checker constructs the recovered concrete node chain with
its actual instructions and retained runtime argument/history cells. This is
component-chain instruction qualification, not proof that every production
program loader, live scheduler epoch or full preset is already integrated.
The rate words are the previously recovered original44.1/48k contexts. No
hardware or complete audible renderer/preset-parity claim is made.

An initial probe without shared-memory permission reported `shm_open failed`;
its apparent coefficient results were not accepted. A later valid-MMU probe
exposed an initial misreading of DSP immediate `MAC #$14` as a scalar20:
the original instruction multiplies the coordinate operand by16. Correcting
that interpretation removed the first mismatch (amount1/tune0). Both failed
hypotheses are retained here; final receipts identify source hashes and the
valid original MMU mapping. Disposable binaries, extracted resource payloads,
seed images and probe scratch were removed by DSP Lab's workspace context.

Private evidence: campaign `agent050-validation-1.json` through `-4.json` and
`agent050-validation-fullrange.json` preserve earlier commands/results. Final
`agent050-validation-fullrange-final.json` records full-range optimized and
UBSan commands, source hashes and scalar results. Firmware and
resource payloads are not included in the patch. No dependency commits,
plugin installs, device changes or firmware publication were performed.

Root review found the initial receiver admission unnecessarily capped values at
127 Q16. Original callbacks permit the remaining positive fractional24bit
coordinates; the owner now admits these after the exhaustive qualification
above. There is no evidence supporting the former exclusion.
