# Investigator086: original wave-cache producers

This component implements the original request, pending-selection, packed-spectrum,
metadata, scratch-workspace and eviction primitives. It does not substitute a
captured decoded cache or an approximate waveform for a cache miss. The separate
087 continuation owns frequency-array construction and the literal fixed-point
FFT/band producer. Automatic source compilation, service-budget scheduling and
complete normal playback remain separate integration work.

## Actual resource domain

The authenticated firmware has100 ROM index rows at X5FF2B +2×index. Index0 has
an actual zero packed-source pointer; indices1–99 have nonzero packed ROM
headers. This is the exact ROM cohort, not proof of a separate user-table loader
or a missing hundredth packed waveform.

The original index0 path returns definition5FB87. It is **not silence**: its
single band has center5F986, scale512, final ceiling7FFFFF and the authentic
1025-word sample window5F786–5FB86. The private resource adapter exposes that data
as a one-frame `WaveTable`; it generates no samples. Definition5FB90 is the
separate pending path, with scale0 and center5FB96. Returning that pointer does
not certify a completed cache entry. Its literal boot words remain available
through the authenticated data adapter.

`research/extract_wave_cache_producer.py` writes a private data-only resource:
100 packed-source pointers, original geometry rows, the static source0/window
and scratch twiddles, both definitions, and the packed spectra from5FFF3 through
6F8BC. It does not contain executable firmware or a previously decoded capture.
The exact bootstrap image has zero decoded pointers. `bootWord` exposes only
words actually supplied by that image. A terminal packed prefetch can reach
6F8BD, which belongs to mutable heap backing; the adapter deliberately does not
invent its value. The actual heap initializer/resource owner must supply it.
Firmware/resource provenance is authenticated before resource binding.

## Implemented instruction boundaries

| Entry | Behavior |
| --- | --- |
|5FC06 | Actual short-immediate index law, upper clamp, distinct static/pending definitions, hit return and gated pending registration |
|5FBCA | Clear100 decoded pointers while retaining the packed ROM identities |
|5FBD2 | Countdown, usage-bit clear, hot/cold aging, upper clamp, expiry and actual resource release composition |
|5FC2A–5FC4B | Scan the first pending slot and publish its four original packed-header scratch words and source cursor |
|5FDB1 | Real low interval allocation and packed signed-byte squared-magnitude producer, including the final prefetch |
|5FC4F–5FCA1 | Original geometry-row selection, checked **high** allocation and header/band metadata stores; retain uninitialized padding |
|5FDFB/5FE2E | Preserve/restore the actual low X/Y banks, prepare original twiddles, allocate3584 words and release through the actual large-block resource path |

Eviction and workspace release compose the existing qualified
`resource_completion` plan/service/append mechanisms. Releases of at most32
words clear the complete interval before ordinary free-bin insertion. Larger
releases stage the real resource header, canonical queue links and OsTIrus's
immediate DMA payload fill, and retain an issued completion token. They do not
pretend a DMA completion occurred or immediately reclaim that interval.

## API and ownership

`ti2_wave_cache_producer.hpp` uses an explicit synchronous read callback
`optional<Word>(Space, address)`. The callback supplies canonical signed24 X/Y
words. Shared external RAM20000–BFFFF aliases X/Y; low on-chip banks remain
distinct. DSP Lab's fixed write journal owns staged stores and partial lookup.
Untouched addresses remain absent; no zero, unrelated memory or decoded sample
is supplied on failure.

`Plan` returns a staged journal and the next actual interval/resource manager.
Most primitives publish their result only after the whole primitive succeeds.
`releaseRange` is a composition helper that mutates an **unpublished** plan;
its caller must discard that plan on failure. The caller publishes the journal
and corresponding manager together, with the genuine global resource owner.
Rendering primitives allocate no C++ heap storage, perform no I/O and add no
audio buffering. The fixed journal has65536 entries; the primitives use sizable
bounded stack temporaries. A final device/stack and normal renderer gate remains
required. Resource parsing and the source0 `WaveTable` adapter are setup work.

`beginAge` and `ageEntry` expose an `AgeCursor` at each cache-row boundary. An
outer service can publish the successful prefix, admit the actual resource/DMA
event and resume using the authoritative updated manager. The bulk `age` helper
is explicitly the no-intervening-completion transaction. Original multi-eviction
runs can unmask and execute an interrupt inside the resource service. Complete
interleaved scheduling still requires the production event owner and a joined
original sequence; this report does not claim that boundary is closed.

## Verification

Both optimized and O1+UBSan gates pass **110,814,073 exact comparisons each**
against the original interpreter with genuine MMU memory, no emulator faults
and empty stderr, using the published DSP Lab cfa5e042513a51581ed205c051ff0a9b3a9352dc
installation.

The cohort includes4096 lookup cases,64 pointer resets,256 aging cases,
256 pending scans,313 packed producers,198 metadata producers,64 workspace
save/restore pairs and512 source0 selector/sampler vectors. Packed cases cover
all99 nonzero ROM entries with authentic, full-scale and randomized amplitude
inputs, plus16 overlapping input/output cases. All four actual geometry recipes
are used. Heap words, retained scratch, original allocator fields, saved chain
state and emitted DMA command registers are compared. Aging includes multiple
small synchronous releases and one genuine queued large release; interleaved
multiple large completion events remain the boundary described above.

Native synthetic and authenticated-resource modes pass. They check queue/token
preservation, metadata and workspace ownership,100-row `AgeCursor` progression,
missing final-prefetch rollback, independent staged outputs, amplitude sign
null/level positive controls and zero processing allocations. Source0's original
590D3 selector and59121 sampler agree across512 vectors of2–512 samples, including
usage flags and the original static sample data. Cache data has no host-rate
conversion; the supplied selector rate coordinate and geometry remain explicit.
These are component cohorts, not full preset, ARM/device or listening acceptance.

Earlier rejected assumptions and fixture failures remain in a compact private
failure ledger, including the short-immediate threshold, small-free clear,
deferred multi-release interrupt boundary and geometry alias restoration.
Owned raw disassembly, disposable binaries, seeds and resources are removed;
maintained replay sources, scalar receipts and hashes remain.
