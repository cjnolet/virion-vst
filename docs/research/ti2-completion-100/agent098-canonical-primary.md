# Canonical ordinary primary source

`ti2_canonical_primary_source.hpp` implements the ordinary-quality P430
primary-source vector using actual canonical P/X/Y memory. It composes the
maintained saw, spectral and coupled loops, including FM, sync, ring modulation,
internal noise, cold pitch initialization and silent-vector handling. It does
not allocate a decoded waveform atlas or substitute a waveform when a required
word is missing. Self-modified callback sites and global scratch stores share
the caller's journal.

The caller supplies the actual register carrier, canonical read function and
`primary_word::Visit`. This implementation requires actual linear M0–M5,
R6=C00, N0=17 and M6=frames−1. Frames are 64, 128, 256 or 512. It rejects
unsupported quality/code/addressing, malformed register words, missing data
and exhausted journals; failure preserves both the journal and result. These
explicit entry conditions are not authentic startup defaults. Alternate
quality remains a separate integration task. Flags and stack are outside the
register carrier's contract.

`research/check_canonical_primary_source.py` runs 1,024 original-instruction
scenarios spanning all 55 physical rows, 64 waves, all four vector sizes,
saw/spectral sources, coupled mode families, sync, ring, internal noise, cold
initialization and silence. Each optimized and UBSan build checks 245,760
output words and 447,488 memory/code/register values with zero difference.
Live mutations produce 246 waveform-table and 292 pitch-table positive
controls. Native contracts cover missing-data/capacity rollback, exact silent
extent, invalid input/addressing, journal copies and zero processing allocations.

The original upstream source profile initializes the incoming code epoch for
this component check. This is not a full-program bootstrap, complete voice,
normal playback integration, full-patch sound comparison or hardware result.
The wider frame/program/voice/effects coordinator remains required. Firmware,
table words and original captures remain private; the runner removes its
temporary seed and binaries after each run.
