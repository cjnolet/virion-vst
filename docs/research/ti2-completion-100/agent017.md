# Agent017 — original per-voice stereo target producer

Actual investigator `/root/agent017_voice_gain_words`, slot-a. Baseline staged
tree `ce066eada5ea30e4dbfe4f01adb6e395d575fe5d` is preserved. This change owns
only the new voice-gain kernel, its private-resource extraction, checker,
native tests and report. Engine, Patch, effects, schema and shared DSP are
unchanged. No full-patch fidelity or completed Engine integration is claimed.

## Original word contract

`ti2_voice_gain.hpp` implements original ordinary `B8A..BD6`, including the
`50463..50479` dirty-source callback. `processVector` consumes original signed24
source/control/history words and the private six-word X/Y pan resource. It
snapshots and clears voice dirty, applies the callback's source ramp or dirty
cancellation, emits stereo targets from PREVIOUS gain/pan history, then updates
that history. It validates inputs before changing caller state. Source vectors
must have 2..128 words; the original zero-count DO case is outside this contract.
There is no inferred reset, callback clock, smoothing, native-unit conversion,
float bus calibration or approximate pan curve. Calls allocate no memory.

`advance` exposes the exact post-callback B97..BD6 boundary independently.
`dirtySource` exposes the source callback. Its effective dirty word is Y3A,
which is separate from the already-cleared per-voice X(r2+2A) field. A low
X(r0) voice level cancels effective dirty and leaves source untouched. Otherwise
the callback scales the original X source vector with its original ramp.

The dirty-bit0 override is signed minimum `0x800000`, not integer128. The
producer's initial MPYI immediate has a different scale from a register MPY:
its absolute transferred control is `floor(abs(control)/4)`. A tested /2
hypothesis failed immediately at the amplitude intermediate and was corrected
before integration. Accumulator fractions survive MAC chains until original
word transfers; the pan control B-to-B transfer explicitly limits before ADD
and ABS. Branch selection uses the resulting accumulator sign. Targets use
convergent rounding; new pan history uses truncating signed24 transfers.

No private coefficients are embedded. `research/extract_voice_gain_tables.py`
reconstructs the owned TI2 loader command stream through existing Virion and
DSP Lab sparse-memory facilities, checks producer instruction identity, and
extracts X/Y B43..B45 into a strict private resource with provenance hashes.
`loadPanCoefficients` rejects wrong versions, missing/out-of-range words and
trailing data before publishing a resource. The caller explicitly supplies it.

## Exact integration seam

Preserve separate voice X source words before Engine's scalar and paired
`processWord` results are divided by1048576 and multiplied by floating pan,
amplitude, velocity, punch and modulation gains. Those native products cannot
stand in for this producer's control words. Inputs map directly to original
memory fields in `Controls`; the input names intentionally identify these
fields rather than guessing a native-unit inverse. In particular, source
amplitude Y7, amplitude-velocity X(r2+23), amplitude base Y(r4+111), pan
Y(r4+2B), velocity X(r0+2F) and modulation/control depths must come from their
actual original-word producers. Their complete native binding remains open.

At each original vector boundary, ordinary graphs call `processVector` with
X(r1+20), X(r0), X(r1-40), X(r2+2A), the X source vector and that voice's
X(r2+24..26) history. Pass returned left/right targets independently to agent014
`insert_bus::accumulateVoice`, using the already source-edited X vector, original
X1F86 fade, original ring offset/length/shift, and a DISTINCT preceding-target
history per voice per channel. Publish returned `publishedAmplitudeSource` to the downstream X5413A word
consumer and retain returned effective Y3A separately where needed.
The gain-producer history and mixer interpolation
history are different objects. Do not multiply amplitude/pan again or sum voices
in floating point before the original MACR ring operation. Drain via
`takeInsertVector` at the original 64-word boundary, then process original word
highpass/Character routing. X1F86 appears in both stages because the original
reads it in both; removing one read changes the algorithm.

Special graph pointer `0x50201` dispatches P50444 and returns
`twoPassRequired` before mutation. It must not fall through the ordinary path.
Original P50444 temporarily sets voice control positive maximum and runs the
ordinary tail with N2=24, restores voice/part registers, sets control signed
minimum, copies Y source into X, runs again with N2=27, then restores the saved
control. Thus it needs two histories and source/vector routing between passes.
The current API does not implement that surrounding routing or claim this graph
is absent from Single mode. An Engine owner must implement and qualify that
branch, or report its explicit unavailability; no fallback is provided here.

## Validation and retained evidence

`comparison/reference/voice_gain_check.cpp` loads local user-owned original
instruction words and executes their interpreter. Seed170057 covers65536
post-callback vectors, including signed rails, negative coefficients, dirty
sentinels, arbitrary valid private-table replacements and repeated histories;
alternating cases use the actual extracted private pan coefficients. All131072
targets and196608 history words match, with amplitude and pan intermediates
also checked. A separate4096-case source callback cohort checks dirty
cancellation/ramping. Another4096-case connected ordinary B8A..BD6 cohort checks
source edits, dirty consumption, stereo targets and all history words together.
Maximum word error is zero. Special P50444 execution is not in that cohort.

Native O2 and UBSan tests pass with Wall/Wextra/Werror/pedantic. They check
history ordering, sentinel/rail transfers, source ramps, invalid-state atomicity,
strict resource parsing and the explicit special-graph rejection. No Engine
or full audio test was run. The final component interpreter has one successful
MMU mapping and no reported emulator fault; this is not a two-DSP full-audio
qualification or 512-byte program-readback claim. Earlier sandbox fallback
runs agreed numerically but are superseded by that qualified component rerun.

Private receipt and exact compiler/run recipe are retained under campaign root
`private/ti2-completion-100/agent017/`. They contain source/input hashes and
scalar output, no audio or extracted tables. All generated executables and
private resources used DSP Lab `audio_workspace()`; cleanup was verified.
