Archived execution protocol. This candidate checkout contains the resulting sound changes; the measurements and investigator source analysis ran in the separate clean baseline checkout at the revision below. Do not treat this dirty candidate tree as that baseline. Private input/campaign configuration is not distributed.

# EDM sonic similarity: 256 actual preset investigators

This is a user-authorized investigation, frozen at main
9671570957e871390c7636976e4809abb3c6ec75. The coordinator is additional and
does not count toward the requested 256 distinct preset investigators.

Read the Virion/DSP Lab skills before changing runtime or shared mechanisms.
All local paths below resolve against this checkout. Do not publish private
tables, original audio, firmware or SysEx. No device activity, main push,
dependency upgrades, shared reference edits or CPU timing is authorized here.

## Mission for preset investigator N

1. Read `private/edm-parity-256/tasks/NNN.json`. You exclusively own its
   `own_directory`. Create that directory, and write only there. Do not edit
   production code or another investigator's outputs. Root owns integration.
2. Read the task's fresh `measurement` JSON, the recorded actual raw version-12
   controls, and relevant current importer/Engine/FX source. The measurement
   producer runs independently; if your file is not ready, inspect source first
   and ask the coordinator rather than inventing a measurement. Historical acid
   metrics are supplementary, tied to their own source and single-note recipe.
3. Identify this actual preset's most actionable discrepancy: level, spectrum,
   attack/hold/release, stereo, clipping, clock, mapping, routing, unsupported
   processing, or reference limitation. Cite actual per-preset metrics and
   current source locations. A magnitude spectrum alone does not prove a
   transfer law or an audible defect; avoid identical canned reports.
4. Trace at least one implicated raw control through import to its real consumer.
   Provide a precise falsifiable hypothesis or a documented already-explained
   limitation. Inspect the shared `findings.json` if present so you can supply
   a corroborating/null preset for another investigator's proposed cause.
5. Write `report.md` (about 250 words) and `result.json`, then return a short
   result to the coordinator. No large builds/renders: root runs shared frozen
   audio and candidate tests. A small arithmetic/source check is fine. Aim for
   a focused investigation, not an open-ended standalone reverse-engineering
   project. Root can assign measured followups to your same identity later.

`result.json` must contain: number, id, name, investigator_identity (your actual
task name), baseline_commit, evidence_paths, raw_controls (selected named
values only), observations (actual metric values), source_locations,
primary_stage, hypothesis, cascade_followup, controls (positive/null presets or
explicit raw interventions), proposed_change (or null), confidence, limitations.
Keep `no_new_audio_measured: true` when you analyzed centrally measured audio;
that analysis is useful but is not an independently executed capture.

## Reference and comparison contract

The verified historical reference is the stock calibrated OsTIrus TI2 software,
with 256 source/audio/readback hashes, all 512 upgraded values per program,
two DSP MMU mappings, zero faults, and 44.1/48k tuning calibration. This is not
physical TI2 hardware. Stock cross-DSP handover suppression can affect high
Unison polyphony: require fresh single-note/allocator controls before attributing
those chord differences to signal gain. Historical observations do not prove
all possible voice histories or free-running phases.

Primary full-patch recipe: 48kHz, block256, 288000 frames; MIDI48/55/60 at
velocity100 on frame24000, off frame168000. All authored processing remains.
Native explicitly uses each patch's factory BPM as its host BPM; no new local
ARP clock is restored. Eight resources match current inputs, including the
version4 filter. Direct Engine rendering is not MPC worker/deadline proof.
Offset0, no normalization, fitted level, pitch, phase or delay. Attack, held,
release and whole-file errors remain separate. Clipping, silence, invalid
conditions and undefined metrics must remain visible. No universal sonic
equivalence threshold is invented by this campaign.

## Cascading investigation requirement

Keep an independently supported improvement while diagnosing its side effects.
Trace preset import, oscillator/source balance, filtering, saturation, EQ/FX,
patch gain, state and modulation in order to locate the first changed dependency.
Then isolate the exposed bug, expected behavior, reference confound or unresolved
effect. Retain failed hypotheses and all regressions. Do not compensate with
arbitrary gain, limiting, preset-name exceptions or weakened gates. Require
positive/null interventions and joint affected/unaffected preset validation.

## Coordinator contract

Launch exactly 256 distinct preset investigators, N=001..256, one per task.
Use at most two live preset workers alongside root and coordinator. Persist
actual spawn identities and terminal receipts in `private/edm-parity-256/agents.json`;
same-identity followups never increase the investigator count. Do not count
yourself. Do not fabricate, batch several presets under one identity, or stop
after a pilot. Run consecutive two-agent batches autonomously until all256
terminal results exist. Use fork_turns=none and point each agent here plus its
number; do not copy the conversation into every agent.

Append a compact shared finding per completed preset to `findings.json`, grouping
by real primary_stage/hypothesis. Send root updates every16 completions and
immediately for a concrete fix/invalid-reference discovery. Quality-check each
result belongs to its assigned preset and cites actual metrics and source.
Request same-agent amendments for incomplete evidence. Retain unresolved results
honestly. All investigation artifacts are scalar/source; remove only owned
scratch after saving findings. Root integrates and validates production fixes.
