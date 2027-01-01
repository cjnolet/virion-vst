# Opt-in Saw Engine fixture

`lfo-saw-engine-fixture.cpp` belongs to the unactivated
[`lfo-saw-notification-candidate.patch`](../../docs/research/lfo-saw-notification-candidate.patch).
It uses audit and producer entry points supplied by that candidate and is
therefore kept outside the default `tests/` directory. It is not a passing
regression of the ordinary Engine before that patch is applied.

The maintained default Saw value/resource regression remains
`tests/ti2_lfo_saw_test.cpp`. The optional inverse-curve resource and pure Saw
value API do not automatically enable the separate Engine notification
candidate. Historical candidate checks retain their original source hashes
and must not be presented as qualification of the merged default path.
