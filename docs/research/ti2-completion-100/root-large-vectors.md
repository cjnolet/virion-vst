# Original 512-word voice partitions and ring arithmetic

The canonical voice context now accepts the original graph exponents through9,
including256/512-word partitions. Both recovered filter stages, ordinary/split
voice gain, dirty-source processing, source-vector exchange and ring accumulation
accept these larger vectors. The explicit Engine word bus stores512 words per
voice and can copy the complete source without allocation. Its older128-word
copy calls remain supported for smaller vectors; undersized output storage
rejects before mutation. This does not supply the complete automatic renderer.

The expanded original comparison exposed a real accumulator defect: repeated
ring-ramp ADDs must wrap to signed56 bits before the next limiting signed24
transfer. The previous unbounded native accumulation first diverged on a
512-word vector at an intentionally independent gain shift. Masked DSP Lab
`sign_extend(...,56)` preserves the actual register arithmetic. The corrected
implementation passes the original failing broad count/shift cohort as well
as coherent graph partitions; no failing cases or thresholds were removed.

`research/check_large_voice_vectors.py` runs separate legacy and expanded
original-instruction cohorts in O2 and UBSan. Existing oracle entrypoints
preserve their legacy geometry and RNG draw order; `--large-vectors` explicitly
selects the expanded cohort. Tests cover original partition production and
advancement, ring wrap/saturation/history, both ordinary and Split passes,
Split source filtering/exchange, all four complete F1/F2 routing families,
physical histories and live route transitions. Native tests additionally cover
Engine source collection at256/512 words, scalar/paired and callback splitting,
worker-copy ownership, undersized-copy rollback and zero rendering allocations.

The [validation receipt](../../validation/ti2-completion-100-large-vectors.json)
records scalar results and source hashes. Every original case used a genuine
MMU mapping with no stderr diagnostics; temporary seeds, binaries and overlays
were removed. Initial checker unsigned-comparison failures, a checked-helper
mask precondition failure and the actual accumulator counterexamples remain
private with the campaign recipes. No firmware or extracted tables are public.

These are explicit component/Engine adapter checks. They do not qualify
automatic graph scheduling, complete source/control/effects ownership, full
preset audio equivalence, two-DSP streaming or MPC hardware performance.
