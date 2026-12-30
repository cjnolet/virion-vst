# Canonical voice saturation

All fourteen original Single-mode saturation modes now have canonical register/memory calls: Light, Soft, Middle, Hard, Digital, Shaper, Rectifier, Bit Reducer, Rate Reducer, Rate+Follow, LP, LP+Follow, HP and HP+Follow. The paired original table pipeline, explicit A1/A0 transfers, mutable tables, raw modifier addressing, current coefficients, shared filter histories and divider accumulator are preserved. The B5B dispatcher skips its original processing on Moog programs and follows the actual current callback otherwise. Unknown callbacks and missing data return errors transactionally.

Published DSP Lab22502 O2 and UBSan checks matched8,192 scenarios and6,384,260 exact word/register outputs with current table mutations. Native tests exercise every pipeline without allocation and verify late missing-word/capacity rollback. These checks establish explicit component-entry fidelity, not complete Engine rendering or hardware qualification. Condition flags/stack are outside this carrier boundary.

Retained failed hypotheses cover the rate-reducer conditional instructions restoring CCR and the missing dispatcher word being overwritten by an unsupported-callback status. Receipts/replay recipes are private; firmware, decoded instructions and extracted resource tables are never included in public source changes.
