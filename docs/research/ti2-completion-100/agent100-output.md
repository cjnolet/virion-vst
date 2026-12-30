# Canonical drive and voice output

The canonical B56 entry now performs original current-word drive smoothing, including P244/P1B9 and mutable gain lookup, physical-history persistence, actual source prefetch and raw modifier addressing. Split runs its separate X and Y source drive histories.

Canonical B93 performs original dirty-source handling, old gain-target publication, new amplitude/pan history, current L-memory pan profiles and both calls through P10D2. P10D2 retains its distinct ramp/constant/zero-gain cases, exact source prefetch at a ring split, current history/continuation records and per-voice MACR limiting. B8A and P50444 retain the Single-mode Split two-pass controls, source copy and separate gain histories. No native float mixer substitutes for these word operations.

Published DSP Lab22502 O2 and UBSan passed 12,288 scenarios and 35,620,320 exact word/register checks, including deliberate positive/negative constant gains, zero-gain branches, final-ring-word split, raw modifiers and current signed controls/profile words. Every complete entry also passes allocation-free processing and late missing-word/capacity rollback checks; output continuations other than original BE8/BF7 return an error transactionally. These are component-entry checks; full Engine and hardware qualification are separate.

Retained failures cover a P244 immediate-MAC half-scale misreading and signed24 transfer when saving M6. Scalar receipts, original replay commands and failed recipes remain private. Firmware-derived data and decoded instructions are excluded from public changes.
