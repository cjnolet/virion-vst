# Phaser to Classic Chorus publication

The native runtime forwards the earlier EQ/Phaser journal to Classic Chorus before either owner publishes. The retained test aliases the 48 Phaser words with the Chorus ring and compares 64 visits with an independent serialized prefix. It checks final output, the complete heap, retained histories, late POSTMIX rollback, mismatched memory rejection, cleared borrowed pointers and zero processing allocations. A negative control uses the uncommitted aperture without staged writes and produces different retained ring words.

Both optimized and UBSan builds pass. The combined through079 gate passes 22 suites in each mode against published DSP Lab 034a2c5. These tests establish component composition for the declared synthetic fixtures; automatic graph compilation and complete preset playback remain open. See the corresponding validation JSON for retained failed fixture attempts and final private receipts.
