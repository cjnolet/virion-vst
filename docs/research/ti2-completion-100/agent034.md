# Agent034 — original MAIN constructor plan

Implemented `ti2_main_graph_plan.hpp`, private constructor-resource extractor,
and original-instruction differential checker. This is a constructor/control
component result, not complete Single audio qualification.

The key correction is actual descriptor order. MAIN56540 selects Filter Bank
from X56698/table576DF (raw275), **before** HP56557. MAIN56548 selects distortion
X5669F/table56B39 (raw228);5654F selects chorus X566A9/table56E10(raw103).
After common gain56563/67 and early watchdog5656B,5656E selects table57323 from
X5668E(raw266). That is a different module, not Filter Bank. Its selector0 is
nonempty:57340→57346→5732A→50C93 performs owner-dependent work. Wet0 does not
prove its absence. Agent032 received these corrections directly and corrected
runtime placement/gates. Late tail56589 precedes delay/reverb5658C..A2.

The private resource contains seven actual selector tables, wrappers, alias
ports, port counts and immediate-empty-body flags. The native producer checks
all seven callbacks against the existing authenticated raw512 receiver
metadata and constructs ordered selections from actual dispatched X566xx
coordinates and X1F04. It preserves empty wrapper alias registration instead
of inventing a pointer0. Exact selector semantics include the original
subinteger coordinate behavior: values below0x10000 remain integer table
indices; values at/above0x10000 shift16; clamp maximum; X1F04zero forces0.

The maintained plan exposes the sixteen actual MAIN stage sites and control
dependencies. Simple selector ingress bodies are provided for103/266/275/282.
Raw228 and510 deliberately require their **actual destination coordinates**:
228's callback50751 invokes56C70 with current-owner/part context and rebuild
side effects;510's5EE81 applies original part/owner tests before writing566B0.
Both MAIN global placements read the same566B0 and inconsistent snapshots are
rejected. A received equal selector or program still advances the successor
request generation. The active owner is never reset by this counter. Counter
exhaustion and missing coordinates/resources/metadata are explicit errors.
P54E05's cached current+previous execution predicate has its own history;
conditional execution does not delete allocated nodes or histories.

Validation: `research/check_main_graph_plan.py` compiles with C++17/O2/all
warnings as errors and runs original P57DFB in the original56300 interpreter.
All2856 cases passed: every raw0..127 selector coordinate, fractional/endpoint
coordinates, all seven tables and enable0/1/positive rail. Original MAIN
arguments, wrapper port counts, alias ports and empty-body observations are
read independently from reconstructed original memory. Metadata mismatch,
resource corruption/truncation, missing coordinates, equal-selector generation
and gate-history checks also passed. One successful DSP MMU mapping, no stderr;
DSP Lab workspace removed. An initial sandbox run produced the correct scalar
results but failed MMU admission(shm_open errno1); rejected, rerun escalated
with actual1MMU. No audio or full-reference result is claimed.

Reproduce using the pinned DSP Lab interpreter and:

```
python research/check_main_graph_plan.py \
 --firmware '/path/Access Virus TI.bin' \
 --original-source /path/gearmulator \
 --original-build /path/build/reference \
 --dsp-include /path/dsp_lab/include \
 --output docs/validation/ti2-completion-100-agent034.json
```

Firmware SHA256:8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a.
Private constructor resource SHA256:
1c99d45612394cced8305e893455b7d0ceb8033636928a83fce1dd806f21b985.

Limits: recovered resources are the authenticated **loader** constructor-table
snapshot. Startup/runtime mutation must be observed before treating this as a
live universal owner graph. In particular loader Character3 points shared
empty5E6B0; that observation does not override the campaign's unsupported
Vintage3 policy or establish universal bypass. No Character0/7/8 identity is
invented. Exact instantiated heap addresses, allocator capacity/scheduling,
HP coefficient generation, original vector profile, global model DSP,
delay/reverb and context-dependent raw228/510 receiver ownership remain separate
qualification work. The plan supplies ordered config without arbitrary preset
guards, but does not fabricate missing native DSP. Agent032 owns runtime
integration and the explicit P50C93 null-path differential.

Private resource and provenance are copied to campaign private receipts.
Temporary extraction outputs were deleted after copying; generic reconstruction,
provenance, word parsing and workspace infrastructure remain in DSP Lab.
