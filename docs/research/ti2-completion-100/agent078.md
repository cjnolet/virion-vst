# Investigator078 — modern Chorus2–6

This component implements the original Vintage, Hyper, Air, Vibrato and Rotary
node graphs in native signed-word C++. It uses the authenticated private TI2
image identified by SHA256
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
It does not execute firmware in the render path or fit replacement curves.

The original selectors contain32,55,26,26 and148 nodes respectively. Rotary's
nested two-low-pass graph has its own four actual resolved records. Resources
include private typed graph plans, actual coefficient table neighborhoods and
original multirate geometry rows. Missing cells remain unavailable. Generated
resources and disassemblies are private and are not distributed with this code.

`research/extract_modern_chorus.py` authenticates the owned image and extracts
these setup resources. `research/check_modern_chorus.py` reconstructs temporary
original-interpreter fixtures inside DSP Lab workspaces, requires genuine MMU
startup and empty diagnostic stderr, records hashes and removes the generated
seeds, tables and binaries after success or failure. The original reference is
the locally provided OsTIrus/gearmulator interpreter, rather than hardware.

The native owner restores actual compiled argument/history words, continuation
words, buffer addresses and allocation descriptors. Allocation outcomes are
explicit producer inputs; a missing outcome is not an invented null result or
allocation success. This work does not implement the original compiler, DMA or
allocation service. The compiler's actual branch displacement is checked when
its conditional branch is taken. Linear modifier state and the original
executing-DSP scratch and random words must be supplied explicitly.

The original-vector API stages one ordered X-space journal. It forwards partial
predecessor lookups, preserves canonical descriptor/ring/buffer aliases, and
publishes nothing until the enclosing output transaction succeeds. No
resampling, host-clock conversion, float bridge or buffering latency is added.
Processing uses preallocated owner/scratch graphs and performs no allocations.
Returned output contexts clear borrowed predecessor callbacks.

The gain-buffer adapter is investigator080's independently qualified dependency.
The interpolated and nearest readers use the actual R3 records, including the
activity store before target/pointer reloads and the original nonnull branch's
possible descriptor address0. Filter-buffer adapters reproduce paired source
prefetches, biquad source re-reads and the tail history stores. They preserve
source/output/history alias behavior rather than treating the vectors as
independent arrays. The Hyper rate producer also exposes its actual rescale
branch so the adapter preserves both initial and corrected scale stores.

Development qualification checkpoints include the following separate cohorts:

| Cohort | Exact checks | Contexts |
| --- | ---: | ---: |
| Modern scalar control kernels |1,048,576|65,536|
| Simple original record constructors and untouched neighbors |1,175,552|2,048 per descriptor|
| Variable-span memory reader/writers |302,049,280|768|
| First-order/biquad/scaled-filter buffer and history aliases |268,435,456|32,768|
| Complete resolved selector2–6 node graphs |105,303,488|64 per selector|
| Nearest reader full X memory and all low Y scratch |503,377,920|768|

All listed cohorts pass O2 and O1 with UBSan. The frozen075 Tape regression
separately passes674,349,056 exact checks in each build. See the
[development receipt](../../validation/ti2-completion-100-agent078-development.json). Full graph
cohorts compare actual records, buffers, canonical heap, live X words, low Y
scratch and Rotary's saved multirate words. Inputs are explicit signed24 words;
no gain, offset, alignment or coefficient fit is used. The maintained native
fixture separately checks typed admission, independent owner copies, late
POSTMIX rollback, Raw511 predecessor visibility and zero processing allocations.
Its synthetic plans are labeled synthetic, even when parser checks use genuine
private resources.

These are component and controlled original-node topology results. Automatic
resource ownership/scheduling, normal imported preset playback and hardware
performance require the broader integration gates. Development DIV-header
overrides are recorded explicitly; immutable published-pin replay remains a
required final gate. No complete TI2 playback-equivalence claim follows from
these component checks.
