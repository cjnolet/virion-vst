# Agent 003: exact Filter Bank receivers and insert topology

This implements the original TI2 Filter Bank **stored control-word adapter** and
an original-instruction differential checker. It does not implement or enable a
replacement Filter Bank audio processor. Existing approximate carrier, BP,
Vowel, Comb and XFade paths are not promoted by this work.

## Implemented contract

`include/virion/ti2_filterbank_controls.hpp` accepts the original selector0–11
and six seven-bit controls. It returns the stored words used by their receivers:

| Control | Original stored coordinate |
|---|---|
| Type275 | `raw * 65536` |
| Mix276 | `raw * 65536`, except127 becomes`0x7fffff` |
| Frequency277 | `raw * 65536` |
| Resonance278 | `raw * 65536` |
| Shape Left279 | `raw * 65536`, except127 becomes`0x7fffff` |
| Shape Right280 | `raw * 65536`, except127 becomes`0x7fffff` |
| Slope281 | `raw * 65536` |

This distinction must survive later native metadata/automation integration:
normalizing every axis by127 would silently conflate distinct original domains.
Out-of-domain input returns no value and is not silently clamped. The adapter
allocates nothing and has no persistent state or added latency.

`comparison/reference/filterbank_controls_check.cpp` executes the supplied
original handler bodies through OsTIrus's DSP56300 interpreter. All896 checked
stored words match, across128 raw coordinates and seven receiver axes. Another
589,824 original transitions match the continuous receiver-body law: below
`0x7e0000` the signed24 coordinate is unchanged; at/above that point it becomes
`min(0x7fffff, 2*coordinate - 0x7e0000)`. This exhausts the full high-end
transition interval at individual word precision and checks65,536 deterministic
signed-domain coordinates for all three expanded receivers. It qualifies the
receiver bodies, not the producer or scheduling of fractional automation. The
selector cycles through its12 valid values. No original images or tables are
embedded in the checker or adapter. Native checks independently cover all128
coordinates, invalid values, endpoint distinction and type classification.

## Original dispatch and remaining model work

The retained TI2 image identifies the selector dispatch table atP:`0x576e0` and
the seven receiver entries atP:`0x576ec`, `0x576f7`, `0x57702`, `0x57707`,
`0x5770c`, `0x57717`, `0x57722`. Selector entries reference template builders;
linear disassembly of their descriptor payloads is **not executable DSP code**.
The templates assemble chains from control/audio kernel fragments and mutable
state. Subsequent model-specific agents must recover these chains and check
actual arithmetic/history, rather than transcribing descriptor data as opcodes.

The six missing-static-work EDM programs use three families: Vowel(type3),
Comb(type4), and6-Pole XFade(type8). The private receipt identifies their exact
source occurrence IDs; public source does not copy their payloads.

Suggested next ownership is one agent per Vowel, Comb, each XFade pole family,
and each LP/HP/BP VariSlope model. The existing BP implementation explicitly
approximates a measured response; its presence does not close exact recovery.

## Integration boundaries

The new adapter intentionally does not edit Engine, Effects, Patch, MPC schema,
UI, or Makefile. Integrating raw receivers into exact processors will require
retaining their domains, compatible snapshots and native preset defaults,
explicit edit semantics and stable existing parameter identities. Feeding these
words back through the existing guessed coefficient/audio models would not
satisfy the user's requirement.

The focused original-Mix probe is `comparison/filterbank_receiver_probe.py`.
It composes the maintained TI-specific capture adapter and DSP Lab transport,
metrics and disposable workspaces. It requires both initial and final512-byte
readbacks, two original MMU mappings, zero faults and finite nonsilent audio;
it compares full stereo arrays at offset0 with no fitted gain/time/polarity.
A tiny optional-final-readback flag on the existing capture function leaves
its prior callers unchanged.

Private source/image hashes, build recipes, successful native/instruction
receipts and failed setup attempts are retained under
`private/ti2-completion-100/agent003/`. A first checker build incorrectly treated
upstream headers as project headers and failed on upstream warnings; external
includes are now system includes with warnings-as-errors retained for local
code. A second build caught two signed/unsigned comparisons in the checker,
which were corrected. A retained legacy reference binary rejected the modern
final-readback argument before rendering; it supplies no audio evidence. The
fresh OsTIrus test rebuilds the current maintained renderer from the retained
read-only original libraries and calibrates its sample-rate handling afresh.

## Fresh original results and cleanup

The rebuilt, freshly calibrated OsTIrus renderer executed14 new TI2 contrasts
at48 kHz: types5–11, each at Mix0 and127. Both complete512-byte readbacks
match in every arm, all runs have two MMUs and zero faults, and every output is
finite and nonsilent. Every type's complete stereo output arrays are exactly
equal between its Mix endpoints. Six distinct WAV hashes occur across the seven
models, so the family contrasts are not one repeated output. These are static
Mix-endpoint controls at one frequency/resonance/shape/slope setting, not full
model fidelity or general original lifecycle evidence.

The actual renderer source, binary, calibration, firmware, event, patch and
readback hashes are preserved in the private receipts. The fresh renderer hash
is`257600152622a1e2443df9fd48faa87f1a76d62b8c2c7974701b909b10c5a1da`.
All owned executable, object, calibration audio, contrast audio and input/state
scratch workspaces were removed; no audio or extracted firmware tables are in
the maintained patch. No install, restart, source commit or push occurred.
