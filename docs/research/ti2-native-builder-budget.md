# Native builder countdown and budget selection

`ti2_canonical_builder_budget.hpp` implements the original P550AA countdown
and P550C0 budget-selection prefixes. It uses the actual ring-meter helper,
R7, busy words, free-word count and selected phase stored in canonical RAM.
It does not infer original processing cost from host elapsed time.

An accepted prefix ends at the original shared RTS or the actual JMP(R0)
boundary. `Frontier::returned` distinguishes these outcomes. Selecting a phase
does not execute it or establish a complete P550AA service: its concrete native
owner must run that phase before resuming at P550C0. Unknown phase words remain
visible to that dispatcher instead of becoming successful placeholder calls.

The native contract checks countdown clamping/rearm, negative active state,
the exact load/free thresholds, busy guards, literal phase selection, atomic
late/capacity/frontier rejection and zero allocations. It is included in
`ti2-completion-test`.

The original comparison passes 768 ordinary-mode entry scenarios and
805,329,408 exact checks under UBSan, with zero differences. It includes
88 selected-phase boundaries, 680 actual returns and 78 countdown resets.
Physical P/X/Y and every R/N/M, data and accumulator field are checked.
Original SP/SC distinguish a selected phase's retained caller frame from an
actual return; LA/LC and pending interrupts are also checked.

Run with the pinned DSP Lab dependency and matching verified interpreter:

```sh
python research/check_canonical_program_supervisor.py --builder-budget \
  --force-interpreter --ubsan --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/provenance-verified-interpreter-build \
  --output /private/fresh-builder-budget.json
```

The program-builder phases, resource/event ownership and ordinary Engine
activation remain unfinished. No frontend control becomes qualified solely
from this prefix. See [the receipt](../validation/ti2-native-builder-budget.json).
