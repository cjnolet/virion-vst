# Native global reset/state service

`ti2_canonical_global_reset.hpp` implements the actual P52F9D counter and
negative reset branch, P52FB4 activity/timeout path, P52FCE six-message replay
across16 channels, P52E06 All Notes Off protocol output, P52E95 front-panel state
and P52E17 queue clear. It preserves original short-immediate scaling, raw56
counter arithmetic, ordered physical stores and address updates. Native reset
replay now enters the public `midi_router::Entry::mirror5231D`; the existing
queued52CAD API and behavior are preserved.

`process(Entry, Registers&, Read, Writes&, Calls&, Result&, maximumResetMessages)`
commits registers, journal, value-owned Calls and Result together. The default
reset budget is96 messages; an exhausted budget reports `budgetExceeded` and
rolls back. Missing words, invalid addresses/state, downstream failures and
capacity errors also preserve all outputs. Processing allocates nothing and
performs no host I/O or artificial clock advancement. Calls must execute the
actual5231D/5362B/5360A/52430 bodies in the same provisional memory epoch.

The original comparison binds those dependencies to the native mirror router,
MIDI control ingress, key reset, program lifecycle and protocol ring writer.
It retains independent native/original memory across288 scenes and864 visits,
with14,976 replayed reset messages,1,184 output messages,12 reset cleanup calls
and4 all-stop calls. The cohort covers signed counter endpoints, threshold750,
front-panel disabled/enabled output,55 physical note identities, primary stock
pressure/bend/modulation/volume/expression/sustain and declared program chains.
Five real stock receiver PCs have required positive visit counts. Half the
scenes use declared519B2 store descriptors; the other half restore authentic
bootstrap callback words every scene. No receiver is replaced by a successful
probe in the original comparison.

Both optimized and ASan/UBSan checks pass905,992,992 exact physical-memory and
represented-register comparisons with zero error; maximum ordered writes6,648.
Native contracts separately use explicit dependency probes to check rollback,
message budgets, literal stores, pending forwarding and zero allocation. Both
old and public-entry router contracts pass. See the
[scalar receipt](../validation/ti2-native-global-reset.json).

Program chains cover modes0/1/2/3/4/6/7 with nonmatching global protocol channels;
mode5 requires an initialized allocation/recompile heap. Global handler fanout
to matching program records is not qualified. This is a native service owner,
not activation of normal canonical streaming or complete fallback removal.
Full status/stack outputs, arbitrary interrupts, all program/resource lifetimes,
whole-preset parity, wrappers/hardware and CPU performance remain separate work.
Private originals are preserved; disposable builds and superseded prototypes
were removed after retaining receipts and reversible promotion deltas.
