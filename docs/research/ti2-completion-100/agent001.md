# Agent 001: original Control Smooth word scheduler

Implemented `include/virion/ti2_control_smooth.hpp`, the TI2-specific Single-mode
receiver scheduler with its sixteen seven-word records. This is recovered
control/state behavior, not a guessed smoothing time and not a complete
Engine/host integration. The native component composes DSP Lab's maintained
integer floor-transfer and sign-extension operations; it embeds no firmware,
coefficient resources, disassembly or original instruction words.

## Original behavior recovered

The original mode setter is P51AFC; receiver admission is P51A10; ordinary
consumption is P0C1C; musical service is P51A8B; flush is P51AA9. The note-on path
at P5338A flushes when the stored mode is exactly3. Receiver eligibility is an
explicit original-callback condition, never inferred from whether a knob is
continuous or whether a voice is sounding.

* Off dispatches the incoming value directly. Existing queued records are not
  implicitly cleared when the mode changes.
* A newly allocated receiver starts with current equal to target, so its first
  eligible edit is immediate. A matching retired receiver instead retains its
  previous current value.
* On computes a signed constant increment from the control delta and the
  original bounded coefficient, then applies the separately supplied global
  service shift and clamps exactly at the target.
* Auto's large-jump policy applies only to an inactive matching receiver. It
  moves current to target plus0x300 and preserves the original tiny downward
  tail. Retargeting an active Auto record keeps its current point and uses the
  ordinary ramp. The signed floor transfer is significant.
* Note uses the ordinary receiver ramp and flushes pending targets at the
  original note-on boundary; it is not modeled as an invented note-only latch.
* The seventeen Quantise modes use their original public musical subdivisions,
  represented in192 ticks per bar. Their records do not run through ordinary
  consumption. Musical pulses and the two explicit reset conditions govern the
  retained countdown and flush.
* All16 active slots can be occupied. A new receiver then follows the original
  direct-dispatch path; no unrelated active receiver is evicted. This is the
  authentic queue-exhaustion behavior, not substitute DSP.

The special receiver descriptor4FC0B with original partY[-2] equal to zero has
its recovered eight-raw minimum coefficient. The adapter supplies that context.

## Verification

`tests/ti2_control_smooth_test.cpp` passes atO2 and with undefined-behavior
sanitization. It includes explicit first/repeated edit, retired history, active
Auto retarget, exact On increment, Auto tail, Note flush, musical subdivision,
16-record saturation and no-render-allocation checks.

`comparison/reference/control_smooth_check.cpp` compares10,752 state transitions
against the user's original TI2 instruction images executed by the local
OsTIrus DSP interpreter. All21 modes, mode changes, multiple receivers, ordinary
shifts0 through8, musical/reset and note flush services are covered, including
all112 record words after every transition. The independently extracted private
musical table comes from the loader image. No candidate table populates its
original oracle. The final run has an actual DSP MMU mapping.

The receiving oscillator/filter/effect callback is intercepted at P0CB4. The
release interpreter executes a complete DO loop inside one call, so the
checker steps each of the literal16 original record bodies at that boundary.
This is bounded instruction/state equivalence, not whole-patch audio fidelity,
MPC performance, or proof of original callback/host cadence.

Retained failed checks identified two real implementation details, now fixed:
retired matching receiver history and active-versus-retired Auto retargeting.
Other failures were probe setup: observing inside a monolithic interpreter DO,
omitting the flush wrapper's owner-token setup, and clearing SP without using
the emulator's required five-bit SC setter. They remain in the private receipts;
no numerical gate was relaxed.

## Required integration and follow-up

1. Preserve raw A153 as authored state and call `setMode(raw)` without resetting
   records/countdown on a live mode edit. Distinguish a fresh instance from a
   program/history transition; do not silently treat every update as fresh.
2. Route eligible original receiver events through `receive(descriptor,word,
   eligible,specialContext)`. Its input/output domain is the original rawQ16
   control coordinate. Keep the authored target in host/project state while
   applying the returned current value to the audible receiver. Never feed the
   temporarily smoothed value back as the authored target.
3. Supply the loader-derived eligibility map and correct descriptor identity.
   Metadata or discrete controls must not be indiscriminately smoothed. The
   original first-program-word predicate is injected until that map is joined.
4. Map the actual original global ordinary-service cadence and dynamic Y4856B
   shift before calling `ordinaryTick`. Map musical pulses/reset conditions and
   the note-on boundary independently. No milliseconds or sample count is
   guessed by this component.
5. Apply callback words through the original receiver's transfer and control
   law. Preserve full-patch initialization order and the16-record history;
   bulk loading can affect which later edits allocate or reuse a record.
6. Run repeated-edit OsTIrus audio contrasts. Earlier one-edit cutoff/pan
   contrasts are insufficient because a fresh record's first edit is immediate.
   Then run exact native import/state/worker regressions and full corpus gates.

No shared Engine, Patch, schema, UI or build files were modified by this agent.
Those integration steps remain open; do not mark Control Smooth Mode complete
merely because this component and its instruction checker pass. No plugin was
installed, no device contacted, no host restarted, and no commit created.

Private receipts and the reproducible local validator are under
`private/ti2-completion-100/agent001/`. All owned temporary binaries and the
extracted table were removed by DSP Lab workspaces after each run.
