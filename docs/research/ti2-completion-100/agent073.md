# Investigator073: Raw511 late signal delay

Implemented the distinct late MAIN5658C..565A2 signal-delay graph. Raw511's
receiver565A8 produces capacity565A7 and coordinate566B1 from the actual Y45
rate context. OsTIrus calls this parameter `6F_Undefined127`; no product name
or external-audio exclusion is inferred.

The exact P5C34A writer advances the retained primary cursor before writing64
words and implements the optional second-bank mirror. P5C273 updates the
activity deadline, selects the actual allocation bank, applies rounded/clamped
delay offsets and replaces64 output words. It preserves single-wrap neighboring
addresses rather than repeatedly reducing addresses modulo ring length.

`raw511_late_delay::Transaction` stages all 256 possible stores against the
actual borrowed heap. Construction restores the actual pointer and eight-word
allocation descriptors. It does not invent allocator success or DMA-populated
memory. Explicit word-output integration runs after late tail retirement and
before POSTMIX; the current-plus-previous gate retains its trailing-zero visit.

Later aliases read own writes, actual Reverb 736 stores, Delay 128 stores, then
canonical memory. Reverb's new journal clears on null visits and commit, so its
unchanged cached ring cannot mask earlier stores. POSTMIX failure preserves
heap, retained descriptors and caller output; commit refreshes earlier caches.

O2 and UBSan each passed 537,723,776 exact comparisons:131,200 producer contexts,
524,288 audio words,536,870,912 complete canonical heap words and retained
state/activity. This includes null allocations, both banks, left/right heap
aliases, extreme delays and negative control values. Five native suites pass
with the installed immutable DSP Lab034a2c5 dependency, including no-argument
synthetic contracts, late-failure retry, trailing gate cadence, shared aliases
and zero processing allocations. Full Reverb journal preservation separately
passes107,156,928 original comparisons per generated/actual-rate cohort under
both O2/UBSan, with 16 actual two-DSP contexts and eleven native suites.

A failed first oracle called an RTS producer as a DSL continuation and timed
out; its corrected JSR wrapper is retained in maintained code. A separate
artificial dual-bank fixture used a short primary bank, unlike the allocator's
32766-word first bank; that incoherent fixture was rejected and is retained as
a failed hypothesis. A missing native source in the first recipe was fixed.
All useful failure receipts remain private; all owned binaries, seeds, builds,
intermediate snapshots and disassemblies were removed.

This closes the explicit producer/audio path. Automatic aligned allocation
service, normal source/streaming integration, MPC host/device acceptance and
complete Single-mode compatibility remain separate requirements.
