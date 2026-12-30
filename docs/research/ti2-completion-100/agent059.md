# Agent059: actual matrix primary-oscillator destinations

Actual investigator `/root/agent059_matrix_primary_destinations`, exclusive
slot-b, staged baseline `c22a8e7bd8025452d7617d65452d92cc831241fc`.
This connects original dynamic matrix publications to the twelve qualified
primary oscillator receivers: raw17–26,31,33. It adds no floating receiver,
normalized matrix sum, source substitute, parameter ID or dependency revision.

## Canonical destination processing

`ti2_matrix_primary_receivers.hpp` supplies a value-owned receiver policy for
`matrix_words::service` and the existing `source_owner::serviceMatrix` entrypoint.
Each actual publication descriptor is resolved through the authenticated raw
metadata table. The policy dispatches the corresponding existing
`primary_receivers::Owner`, preserving the descriptor identity and original
positive signed24 Q16 coordinate, including the fractional interval above127.
An unknown destination family or mismatched callback remains unavailable.

The policy owns actual55 physical X/Y rows, their executing-DSP scan count and
interpolation scratch word. Temporary receiver views bind those owned rows only
while a callback runs. Copying a transaction does not retain pointers into the
preceding policy. Source mix updates the original matching-part Yvoice23 cells,
preserves their signs and leaves other parts, rows outside the physical prefix
and unrelated words alone. The shared revision counter is the same value used
by the matrix service, not a second counter. Complete rows and scratch state
publish only when the surrounding matrix transaction succeeds.

The backend must continue from these same published canonical rows. It must not
replace them with a disconnected native physical-history copy. The existing
source-owner envelope/LFO state occupies distinct cells from these primary
receiver side effects; the native source-owner integration test verifies that
matrix destination publication preserves the updated physical mix histories.
No automatic source/graph ownership or independent service clock is inferred.

## Original-instruction qualification

`research/check_matrix_primary_receivers.py` reuses authenticated primary and
matrix resources, pinned DSP Lab word/integer primitives, provenance and owned
disposable workspaces. Its original checker executes actual C79 and37B, P1F5
and the real destination callbacks. **These are not no-op destination tests.**

Optimized and UBSan runs each compare **448,135,168 words exactly**:

- 32,768 matrix visits compare206,962,688 words: every canonical part word,
  expanded cell, source output, matrix global/notification mark, interpolation
  scratch word and all5,500 physical X/Y cells. Half the visits use continued
  64-visit histories. Tests include all21 dynamic source bodies, six three-leg
  slots, two assigned-LFO legs, source/target ordering, shared target aliases,
  every primary destination, scan counts1–55 and retained other-part rows.
- A second32,768-visit cohort compares another206,962,688 words using16 actual
  note-source context records captured from both original DSPs at44.1/48kHz across
  boot, held notes, controllers and release. The source tables remain private.
  All16 records contain the same table pair in this capture; they are not16
  distinct waveform fixtures. They are explicit current-cell inputs, not proof
  of their producer/lifetime.
- Both destination cohorts include all128 authored coordinates per receiver,
  explicit zero/high/fractional boundaries through7FFFFF, raw64/64.5 waveform
  boundaries, null source depths with repeated callbacks, physical MIDI note
  values0–127 and fractional note inputs. Later cases retain independent
  full-depth/random signed-word and aliased-target histories.
- 16,384 continued matrix→receiver→frontend→source vectors compare34,209,792
  words. The opt-in `--matrix-primary` source-checker mode starts from actual
  raw setter output, runs matrix destinations on the same part/physical owner,
  then continues through original P72F/P566C6 and P430. Full pitch/control
  ranges, live shape/wave/pulse/mix edits,64/128/256/512-word spans and internal
  FM/sync/ring combinations are included. All16,384 source vectors are nonzero.

The original source checker's default and existing053/056 modes preserve their
prior random draws and settings. Separate optimized original regressions retain
exact9,404,416-word default source and21,266,432-word coupled/full-pitch results.
Every original process has one genuine MMU mapping and zero emulator faults;
the strict diagnostic checker rejects fallback mappings and illegal instructions.
Source hashes are checked again after qualification.

Four native suites pass optimized and UBSan builds: the new policy, existing
matrix sources, primary receivers and source owner. New behavior checks cover
metadata/resource/context guards, independent value-copy physical state,
other-part preservation, late unsupported-receiver rollback of every canonical
owner, explicit source-owner integration and4,096 processing transactions with
zero allocations. The receipt is
[agent059 validation](../../validation/ti2-completion-100-agent059.json).

## Limits and cleanup

This closes these twelve actual primary destination callbacks and the declared
continued source cohort. It does not close other destination families,
controller-event ownership, Filter Repeat, global source-cell production,
complete graph/resource/transport ownership, ordinary streaming playback,
full-preset equivalence or MPC/ARM performance. No source coefficient, pitch,
quality or resource guard is relaxed. No production source algorithm changes
were needed to compose the already qualified owners.

Firmware SHA256 is
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`;
DSP Lab remains pinned at
`69f0dfbd2f60086074c1f6837e28a5ae7e06eb76`. Private scalar receipts and the
reproduction recipe are retained under the root campaign's
`private/ti2-completion-100/agent059/`. Seeds, extracted resources, binaries and
transient diagnostic logs were removed by DSP Lab after every case. No audio,
commit, push, installation, device operation or dependency change occurred.
Register `tests/ti2_matrix_primary_receivers_test.cpp` in the ordinary native gate.
