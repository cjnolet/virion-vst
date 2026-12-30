# Corrected identity of the P296 alternate envelope branch

The source-owner component originally named `Y(R4+$32)` "Filter Repeat".
Following its actual setter identifies it as **Input Follower**, an existing
external-audio scope exclusion. Raw ordinal166 is page`0x71`, index`0x26`,
named `Input Follower Mode` in the local OsTIrus parameter description and
[Virion's control inventory](../../virus-ti-control-inventory.json).
The [static identity receipt](../../validation/ti2-completion-100-input-follower-scope.json)
checks the firmware hash, receiver binding, eight instruction anchors and the
matching original parameter-description hash. Native O2 and UBSan tests in the
[combined gate](../../validation/ti2-completion-100-word-processors-integration.json)
preserve the existing nonzero rejection and source-owner state.

The authenticated 512-receiver map binds ordinal166 to `P4F3B9`. That setter
publishes the selected routing word to `Y(R4+$32)`. `P296` tests this same cell
and branches to `P4F365`; its analysis node consumes selected input-buffer
magnitudes and follower attack/release/level controls. This is not evidence for
an additional missing envelope-repeat capability.

The component field is now `inputFollower`; its nonzero guard and numerical
behavior are unchanged. Ordinary synthesis still rejects that external-input
branch through the explicit exact-source API. Historical agent036/043/054/059
and061 descriptions using "Filter Repeat" for this gate should be read with
this identity correction. Their raw-address observations and numerical results
are retained; the incorrect inferred feature name is superseded here.

This correction does not close any other unimplemented synthesis or modulation
feature, and does not substitute the synth output for external audio. It aligns
the remaining-work list with the user's stated external-input exception.
