# Virion engineering goals and plan

## Mission
Deliver a firmware-faithful native TI2-compatible synthesizer for desktop VST3 and MPC Standalone, with substantially lower CPU overhead than processor emulation. The production engine must execute recovered native DSP, not approximate substitutes, for every supported feature.

## Baseline and scope
The [fallback-removal checkpoint](research/ti2-no-fallback-removal.md) documents 24 of 25 active distortion selectors replaced, with Hard (4) remaining approximate and requiring live physical voice-template memory. This is a documented checkpoint, not a fresh engine-wide audit. Six outstanding integration groups are identified; the total number of individual fallback paths is unknown. Standalone reference-test success does not establish production playback parity. Unsupported features (including external audio/vocoder) must be explicitly reported, not silently approximated.

## Engineering plan

1. **Inventory and instrumentation:** maintain a machine-readable inventory of every DSP component, production call site, supported mode, resource dependency, reference receipt and status (recovered, integrated, approximate, unsupported). Instrument fallback invocations and establish baseline counts per component and preset. Keep instrumentation real-time safe.
2. **Startup, MIDI and lifecycle:** connect canonical startup, program/part construction, queued MIDI router, terminal handlers, note allocation, sustain, voice stealing, release, automation, transport and project restoration. Preserve actual returned contexts and resource ownership.
3. **Source and modulation:** connect source initialization, compiler/cache, primary and advanced oscillators, OSC3, quality/unison, envelope/LFO/matrix production and source-vector execution to ordinary streaming. Extend matrix qualification beyond declared cohorts, including retained case512 with valid original state.
4. **Voice audio chain:** integrate canonical control, envelope, filter, saturation, gain, voice graph and output owners continuously with original timing, histories and supported routing. Preserve mono, legato, glide and polyphonic behavior.
5. **Effects:** integrate recovered Character, Filter Bank, Chorus, Phaser, Delay, Reverb, EQ, distortion, postmix and gain/mix graphs with live constructors, shared state, code epochs, bus ordering and program-pool lifetimes. Complete Hard distortion with the actual runtime memory owner; qualify remaining modern MAIN processing and supervisor paths.
6. **Production activation and resources:** bootstrap and package authenticated required resources; connect desktop VST3 and MPC wrappers to the same native engine with qualified rate adapters. Replace approximate paths only after native replacements pass reference and regression gates. Do not substitute silence, guessed state or an unqualified research profile for a working renderer.
7. **Acceptance and performance:** run original-firmware comparisons for all 256 EDM presets, then expand to the supported factory library. Cover multiple notes, velocities, automation, reset, transport, release tails, lifecycle and sample rates. Measure sample error where deterministic, spectral and envelope error, pitch, stereo correlation and modulation timing. Establish explicit tolerances before acceptance; retain failures and regressions. Benchmark CPU, polyphony and real-time behavior on supported MPC hardware and desktop.

## Non-negotiable engineering constraints
- Preserve original execution order, control/audio clocks, fixed-point rounding, saturation, state histories and resource lifetimes.
- Preserve native SIMD and multithreaded voice processing where equivalence and real-time safety are demonstrated.
- Avoid allocations, blocking operations and unbounded work in audio callbacks.
- Use original-instruction reference checks, optimized and sanitizer tests, full native regression tests and wrapper/host tests. Record exact source, firmware and resource provenance; do not hide failed cohorts.
- Do not confuse isolated component parity, preset import compatibility, build success or host tests with end-to-end sonic or hardware qualification.

## Definition of done
- [ ] Every recovered DSP component needed for supported features is connected to normal playback.
- [ ] Zero approximate DSP paths for supported features; zero unexpected fallback invocations across the supported preset library.
- [ ] Complete MIDI-to-audio reference validation with documented coverage and acceptance tolerances.
- [ ] All 256 EDM presets validated, with factory-library coverage expanded and remaining unsupported features documented.
- [ ] Desktop VST3 and MPC use the same recovered native DSP with qualified wrappers and resources.
- [ ] CPU and polyphony benchmarks pass agreed device-specific targets without sacrificing fidelity.

This is the official engineering target and plan, not a claim that the milestones are already complete. Update the inventory and evidence as each integration lands.
