# TI2 canonical physical memory ownership

The recovered owners now have a shared TI2 bank image with independent on-chip
P/X/Y and aliased external RAM. Initialized-word tracking keeps absent state
explicit. There are no invented boot zeros or silent missing-read replacements.
The loader applies supplied seed words in order; initializers may define words
with actual stores. DSP Lab journals publish atomically after full validation.

The original OsTIrus memory implementation and native owner agree on 13,762,560
reads per build over two complete aperture write passes and all three banks.
Both optimized and UBSan runs use genuine MMU mapping. Native checks cover
external boundary aliases, unknown versus known-zero words, independent copies,
invalid-seed preservation, late journal failures and zero processing allocations.
The experiment retains library/source hashes and removes its DSP Lab temporary
workspace. See the [validation record](../../validation/ti2-completion-100-canonical-memory.json).

This is storage ownership. It does not supply actual cold bootstrap, resource
extraction, service cadence or the complete ordinary MIDI renderer.
