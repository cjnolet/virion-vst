# Agent006: original raw receiver binding and ingress

Implemented `ti2_control_receivers.hpp` and the private receiver metadata
extractor. This joins agent001's exact scheduler to canonical raw Single-mode
receiver identities and keeps authored targets separate from dispatched current
words. It is a bounded raw-control component, not complete Engine/host Smooth
Mode integration or a new smoothing approximation.

## Original boundary and identity

P51A10 reads a value/callback descriptor pair, writes the incoming Y0 raw word
to its value cell at P51A12, and uses the address of its handler cell as the
queue identity. P51A15 checks the first original P-word of the callback for
nonzero eligibility. The canonical512 receiver handler cells are therefore
`47B52 + 2*ordinal`; shared callback code must not coalesce distinct descriptors.

The extractor verifies the identified dispatcher/mode/special-context layout
in the user's TI2 firmware and produces a private4128-byte resource. It contains
512 callback identities and eligibility flags, with a bounded versioned header;
no original instruction stream or lookup/audio data is embedded in the native
header. The actual loader-state extraction has172 eligible descriptors and270
distinct callbacks. These counts describe that image state, not feature coverage.
Missing, malformed, truncated and trailing resource data are rejected explicitly.
No guessed continuous-control map substitutes for absent metadata.

P51AF0 compares R2 to the descriptor identity4FC0B. It does **not** compare the
callback code address to4FC0B. None of the canonical512 descriptor identities
is4FC0B. `Binding::specialZeroContext` makes this distinction explicit and checks
that the original partY[-2] context is zero. Additional noncanonical receiver
owners may use that binding predicate with the original scheduler; this adapter
only owns the canonical Single descriptor table.

## Native contract

* `configure` installs immutable metadata for an explicitly fresh owner. It is
  not a shortcut for ordinary live preset or mode changes. Unknown/unobserved
  receiver words remain unknown rather than being assigned invented defaults.
* `receive` stores the authored target before handing the event to the original
  sixteen-record scheduler. Its immediate callback and later service callbacks
  update only the last dispatched word. They never overwrite the authored target.
* A153 is a direct, discrete0–20 mode receiver. It changes mode without clearing
  queue/countdown history. Fractional/undefined modes are rejected, not rounded.
* The callback payload names its canonical ordinal, handler descriptor, callback
  code and unexpanded Y0 word. Original callback A expansion, receiver-specific
  transfer laws and physical-unit mappings are deliberately separate consumers.
* Ordinary, musical and note services are explicit; no millisecond value, voice
  activity guess, native callback size or host transport is made into a clock.
* Value-copying produces an independent working state. The narrower
  `dispatchWorkingCurrent` join lets an independently replayed working scheduler
  update the audible callback without advancing primary records or changing
  authored state. It does not introduce a per-span primary tick.
* A separately observed callback-map change can be published with
  `updateMetadata` while preserving primary queue/history and authored/current
  state. Publication and resource lifetime synchronization are setup duties.
* All ingress/services/callback joins allocate nothing and add no audio lookahead.

## Verification

The native O2 and UBSan suite passes resource validation, all512 canonical
identities, callback aliases, direct mode/ineligible behavior, authored/current
ownership, first/repeated edits, clock/note callbacks,16-slot exhaustion,
working-copy isolation, synchronized metadata updates and no-allocation checks.
Five synthetic extractor tests pass. The actual firmware extractor also passes.

The offline `control_receivers_check.cpp` executes the actual original TI2
instructions using the local OsTIrus DSP interpreter. It passes **80,451**
raw-dispatch/state comparisons across all512 canonical ordinals and all21 modes,
including242 callback-code aliases. It independently checks the candidate map
against an original loader export and actual first P-words; candidate metadata
does not populate original oracle code, pointers or clock tables. Every check
compares callback identities/words, known authored/current values and all112
scheduler record words. A further64 original P51AF0 contexts verify the special
descriptor distinction. The successful original run has its actual single-DSP
MMU mapping and no emulator faults.

The receiving oscillator/filter/effect callbacks are intercepted at P0CB4;
only the original A153 mode callback is then executed. Literal scheduler record
bodies are stepped at the same explicit boundary as agent001's checker. This
proves the declared binding/raw-state boundary, not every downstream audio
callback, global callback chain or physical control law.

## Remaining integration and retained evidence

The map is extracted from loader state. Runtime/self-modifying callback-map
changes need separately observed snapshots; the adapter provides publication
semantics but does not infer when such changes occur. Agent007's distinct global
and per-part working-copy service policy must supply actual cadence, shifts,
pulses and resets. Native-unit mappings, Engine/MPC state and schema binding,
full-patch setup history, repeated-edit OsTIrus audio, wrapper/worker and hardware
qualification remain open. Do not mark Control Smooth Mode complete from this
component alone. No shared Engine/Patch/schema/UI/Makefile was edited.

The initial compiler run was interrupted by a10-second tool timeout and its
owned workspace was explicitly removed. A sandboxed original interpreter run
matched states but could not initialize its MMU mapping; that run is retained
and was not admitted as qualified evidence. The successful repeated run used
sandbox escalation with the same original inputs and unchanged numerical gates.

Small logs, source/input hashes, build recipes and failed attempts are preserved
under `private/ti2-completion-100/agent006/`; the public scalar record is
`docs/validation/ti2-completion-100-agent006.json`. Original firmware remains
read-only. All owned temporary executables, extracted resources, object files
and sample workspaces were removed. No plugin install, device contact, restart,
commit, push or further agent launch occurred.
