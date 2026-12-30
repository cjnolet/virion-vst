# Canonical Comb and modern Chorus prefix

The root integration preserves the original order Comb → EQ/Phaser → Chorus → Delay or Tape → Reverb → Raw511. Canonical Comb uses its8192-store partial journal. Newer owners read newer partial journals first, followed by EQ and Comb, then canonical memory. Untouched addresses remain absent; complete canonical reads are not substituted for partial lookups. The bounded Comb API remains explicit and cannot stand in for failed canonical admission.

Seven native16-vector cohorts compare runtime composition with an independently committed Comb prefix. They cover Classic Chorus and the modern synthetic gain/Rotary admission fixtures, including control reads that alias Comb descriptor stores and Phaser history writes. Six stale-prefix controls discriminate; one disjoint control remains equal. Output, complete heap and retained state agree in O2 and UBSan, with rollback, aperture rejection, cleared borrowed callbacks and no processing allocations. See [validation](../../validation/ti2-completion-100-comb-modern-root.json) for fixture correction history and exact scope.

These are development dependency checks. Complete automatic source/compiler/cache/scheduler/normal playback and final published-divider validation remain unfinished.
