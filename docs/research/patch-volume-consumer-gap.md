# Remaining Patch Volume consumer gap

The normal native render path does not consume every imported destination-1
modulation graph. VerbPad BC is a confirmed example: its fixed LFO2 assignment,
matrix LFO3 assignment and Mod Wheel assignment all target Patch Volume.
Actual import retains those assignments and enables the raw Patch Volume
semantics.

The specialized LFO2 audio bridge rejects the combined graph. The retained
Patch Volume target also marks it unsupported, and the voice VCA correctly
does not treat a part/output-volume destination as voice amplitude. No other
normal-render reader applies that combined destination. The existing original
word-output component accepts a supplied coordinate, but the ordinary Engine
and MPC path do not construct that complete output visit.

This finding reuses the previously completed nineteen matched original/native
calls described in [the level cascade report](volume-saturation-cascade.md).
Disabling only VerbPad's assigned LFO2 changes original full/held level by
+2.301/+5.691 dB while native output is byte-identical. Its original first
region changes by only +0.268 dB, so this omission does not explain the roughly
18 dB early Room-return difference. No new audio captures were made for the
source audit.

A complete correction needs one part-owned retained target combining all
authored writers, typed original-source notifications and an authoritative
handoff across rendering workers. Its coordinate must reach the raw91
coefficient receiver and exactly one post-global-effects/Character output
consumer with the original 64-frame word-ramp configuration and history.
Original source-provider selection and service lifetime are still separate
dependencies. A single-writer LFO2 bridge, per-voice VCA change, velocity-only
owner or constant gain adjustment does not implement this graph.

The gap remains unresolved in the current local candidate. The supported
Room/Send and Chorus-history corrections are preserved separately, including
their complete bank regressions. No placeholder volume normalization or
preset-specific gain exception is introduced.
