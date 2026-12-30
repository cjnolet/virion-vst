# Agent061: canonical matrix LFO/envelope destinations

Actual investigator `/root/agent061_matrix_lfo_envelope`, exclusive slot-b,
staged baseline `3e1a5ef7c12f5a7522e1f44c70c874d4573f3c54`.

`ti2_matrix_source_receivers.hpp` connects the authenticated actual matrix
publications to the existing twelve primary, twenty-three LFO and twenty
envelope receivers. It owns all 55 physical rows by value. Each callback uses
transient source projections of those same rows; envelope descriptor resources
are reconstructed from the current part snapshot on every invocation. Shared
B12–B19 descriptors, notifications, revision and interpolation scratch retain
the original ownership and ordering. Copies retain no pointers into old owners.

`Receiver::serviceSources` advances the current canonical row before running
matrix destinations. Phase clears and sustain retargets therefore remain in
that row on the following source visit. The old separate-State API rejects this
policy through an explicit ownership trait, preventing stale source commits
from overwriting receiver mutations. Other receiver policies remain compatible.
The source entrypoint currently accepts actual external-part addresses only.

A narrow correction to the existing LFO custom-wave setter restores the signed24
extension after replacing its low flag bits. Original execution demonstrated
that preserving bit23 previously produced an out-of-range positive native word.
No waveform approximation, fitted gain, normalized sum, alternate callback or
parameter mapping is introduced.

## Qualification

`research/check_matrix_source_receivers.py` executes the original instructions
using the private firmware and actual gearmulator interpreter. Optimized and
UBSan modes each pass exactly 259,186,688 compared words:

- 32,768 matrix visits, half continued, compare 207,519,744 words across all 55
  destinations, 21 dynamic sources, aliased targets, complete part/expanded
  storage, shared descriptors, globals and all 5,500 physical words. Authored
  and fractional coordinate boundaries and all 24 receiver flag bits are explicit.
- 8,192 actual P5648D source-to-matrix-to-next-source visits compare another
  51,666,944 words. These include 512 source-only nulls, 5,482 current-row shared
  sustain retarget observations, 21,404 current-row phase-clear observations,
  all waveform families and both qualified actual rate words. Live source flags
  use ordinary/envelope modes; the wider arbitrary flag cohort tests setters.

Every qualified original process has one genuine MMU mapping, no emulator
faults and empty stderr. Six native suites pass optimized and UBSan builds;
new coverage includes lossless signed48 physical projections, value-copy
ownership, guards, late rollback, unsafe-API rejection, current-row persistence
and 4,096 zero-allocation processing transactions. Existing original 046, 048
and 051 cohorts pass after the signed24 correction; 048 and 051 also pass their
original UBSan runs. See [validation](../../validation/ti2-completion-100-agent061.json).

An initial source fixture with custom-wave flag bit23 set caused original
invalid reads at 800000/800001. That run is retained as an invalid-fixture
failure, never a qualified pass. Setter testing still covers all 24 flag bits.
Earlier scratch-ordering, signed-flag and syntax failures remain in the private
scalar receipts. No threshold, guard or compared-word domain was relaxed.

## Limits and cleanup

This closes the declared actual LFO/envelope destination composition and source
continuation. Other matrix destination families, controller events, Filter
Repeat, global source producers, automatic renderer/graph ownership, full-preset
sound equivalence and hardware performance remain open. User-facing capability
claims must keep those limits. No Engine/effects/schema/default change,
commit, push, dependency update, device operation or installation occurred.

Private scalar receipts and regeneration recipes are retained under the root
campaign's `private/ti2-completion-100/agent061/`. DSP Lab cleaned completed
workspaces, extracted resources, seeds and test binaries; an interrupted owned
workspace was hash-verified and removed separately. Temporary disassembly was
removed after retaining its generation recipe and these findings. Register
`tests/ti2_matrix_source_receivers_test.cpp` in the ordinary native Makefile gate.
