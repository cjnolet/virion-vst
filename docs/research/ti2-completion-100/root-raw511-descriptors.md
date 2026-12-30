# Raw511 canonical descriptor correction

The original Raw511 writer and reader can address allocation descriptors inside
the same canonical heap as their payloads. A retained descriptor snapshot cannot
override those actual memory words.

`ti2_raw511_late_delay.hpp` now reloads all eight descriptor words when the
supplied aperture contains the record. It forwards earlier staged writes, stages
the primary cursor before its payload stores and the secondary cursor before
its mirror stores, then reloads the record before the reader. Descriptors
outside the supplied aperture retain the explicit restored-state contract. A
partially supplied record rejects with `missingMemory`.

The maximum transaction is 256 payload stores plus four cursor stores, so the
DSP Lab journal has capacity 260. Descriptor and audio publication remain in the
same successful POSTMIX transaction. Native tests exercise all 260 entries,
stale snapshots, partial records, zero allocations and unchanged memory before
commit. Chorus → Raw511 composition and cache-refresh tests also pass.

O2 and UBSan each pass **537,723,776 exact original comparisons**, including the
complete 131,072-word aperture, records inside and outside it, stale snapshot
cursors, mirrored banks and null allocations. The first combined native attempt
exposed an incoherent older Reverb fixture: it supplied random heap words at
its actual descriptor identities while restoring descriptor snapshots
separately. The fixture now initializes the physical records at those same
identities. No identities were moved and no output assertions were relaxed.
That failed attempt and the correction are retained privately.

The [scalar receipt](../../validation/ti2-completion-100-raw511-descriptors.json)
separates original checks from portable native contract tests. This correction
does not provide automatic allocation/DMA scheduling or complete normal preset
playback. Earlier investigator reports retain their frozen pre-correction scope.
