# Agent004: original Channel Volume coefficient law

The implementation recovers the TI2 OS5.1.7 Channel Volume coefficient and
complete static part-gain arithmetic from the user-provided firmware using the
OsTIrus DSP interpreter. It also connects the coefficient law to the native
performance-controller consumer when the original envelope tables are present.
This is not a claim of complete original bus/sample, smoothing or reset behavior.

## Recovered boundary

P233 calls the original control expansion and sustain-table interpolator. This
is the table lookup alone: using the amplitude-envelope sustain target's
linear/table blend would be wrong. The original receiver transfers the expanded
high word before constructing the lookup address. The implementation retains
the lookup's complete accumulator until its caller transfers it to a data word.
It handles raw MIDI and fractional nonnegative controller Q16 coordinates, while
rejecting coordinates outside the original MIDI control domain.

`partVolumeTrace`/`partVolumeWord` also implement P504B8–P504D7, including the
four input control words, both P244 half-table/half-control laws, the staged
multiplication transfers, mode-bit conditional multiplication and final fixed
coefficient. The last two inputs retain firmware field-offset names because
recovering this arithmetic does not independently establish their full MIDI or
Multi ownership. These exact word APIs contain no firmware table contents.

## Native integration and resource admission

`Engine::setChannelVolume` retains the incoming normalized performance-controller
request. `midiController(7, value)` delegates to it. Imported TI playback with an
installed original envelope table uses the recovered coefficient law. An explicit
`ChannelVolumeStatus` distinguishes that law from native-authored linear gain,
missing resources and invalid resources. A TI request made without the resource
is retained and reported unavailable; it does not execute a guessed taper. When
the table is subsequently installed, the retained request is applied. Idle
worker-bank synchronization copies that controller request with the existing
control histories.

The native bus's existing CC7=127 endpoint is preserved by dividing the recovered
coefficient by its full-controller word. This is an explicit **compatibility
bridge**, without audio fitting, rather than the original complete part-gain or
sample-ingress implementation. The exact combined part-word API is available for
that subsequent integration. Native-authored patches retain their existing
linear CC7 policy.

Stored program raw7 is not automatically imported as channel gain: the original
performance controller and bulk program-load ownership are distinct, and ordinary
preset dumps frequently retain raw7 zero. No new Patch/schema/automation field
or synthetic gain compensation is added.

## Validation

- 65,664 complete original P233 accumulators match exactly: all128 raw MIDI
  coordinates plus65,536 deterministic fractional receiver coordinates.
- 13,824 original P504B8 compositions match at all nine intermediate word
  boundaries:190,080 original equalities in total, including the lookup cohort.
- Native synthetic and actual-private-table tests verify nonlinear bus
  consumption, exact neutral endpoint, zero-volume output, missing-resource
  request retention and later application, native-authored policy, callback
  partition invariance and allocation-free rendering.
- The final actual-resource native test passes undefined-behavior sanitization.
- Parent-owned fresh OsTIrus evidence separately verifies five raw7 settings
  against the actual complete original instrument with exact initial/final
  readbacks, two DSP memory mappings and no faults. Those captures establish
  nonneutral nonlinear response; they are not reused as a full native/reference
  sound-equivalence score.

The exact-instruction checker uses the OsTIrus interpreter and locally supplied
original images. Its ordinary sandbox diagnostic reports no shared backing map;
it does not run the JIT/audio reference. The actual whole-instrument audio cohort
retains its independent two-MMU requirement and passed that gate under escalation.

The first checker build failed a signed/unsigned PC comparison under warnings as
errors. Adding an explicit unsigned PC conversion corrected the diagnostic
without changing arithmetic, fixtures or thresholds. That failure is preserved.

## Remaining qualification and integration hooks

The existing native five-millisecond controller smoothing and panic/prepare reset
contract are preserved, tested as native behavior only, and remain unqualified
against original Control Smooth/part lifetimes. Root should connect
`channelVolumeStatus()` to the wrapper's resource diagnostics and use the exact
`partVolumeWord` boundary for the pending whole gain/order replacement. Current
CC7 coefficient admission must not be reported as full original part/bus parity.

Maintained source, original/resource hashes and scalar checks are indexed in
`docs/validation/ti2-completion-100-agent004.json`. Private receipts and the failed
build diagnostic remain under `private/ti2-completion-100/agent004`. All owned
binaries, generated render audio and DSP Lab workspaces were removed. Shared
firmware, tables, libraries and installed plugins were not modified. No commit,
push, installation, restart or additional agent was performed.
