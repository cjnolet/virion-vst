# Agent023: original voice-control producers and bindings

Actual investigator `/root/agent023_voice_control_producers`, exclusive slot-b.
The staged baseline tree is `a612421b78cfb1ea5feb1e87e9e989f20dfa2c29`, above
HEAD `86c8168175c1c34a732f7e26135c4bc843c6597f`; its existing changes are preserved.
This patch owns only a new voice-control header, private resource extractor,
original-instruction checker, native tests and this report. Engine, Patch,
effects, existing voice-gain checker/header and build files are unchanged.

## Delivered composition

`ti2_voice_control.hpp` supplies actual original-word producers rather than an
inverse of the native floating gain. `rawProgramControls` selects the six
proved controls from an imported canonical 512-byte Single payload and expands
them to original Q16 words. `prepare` runs the proved setters and note-velocity
lookup to create `PreparedControls` at admitted note initialization.
`refreshPart` updates live part fields while retaining the two note-owned words.
`bind` composes those results with exact vector-source words into the existing
`voice_gain::Controls`. Calls allocate no memory and invalid operations publish
no partially changed state. No native gain calibration, velocity ratio,
equal-power curve, floating envelope interpolation or normalized pan is used.

| Raw/control producer | Original destination and ownership |
| --- | --- |
| raw10 -> P504ED/P504F1..F5 -> P1B4 | Y(part+2B), bipolar pan with bit0 cleared after the admitted raw10 callback |
| raw90 -> P504FD -> P1C2/P1A8 | X(part+2D), nonlinear LFO2-pan depth using private Y4847D..48485 |
| raw188 -> P504F7 -> P1B4 | X(part+2C), amplitude velocity depth; setter does not update Xvoice+23 |
| note velocity -> P53435..39 -> P1B9 | X/Y(voice+2F), expanded original velocity word |
| P5047A..481 -> P238/P1A8 | X(voice+23), amplitude velocity coefficient latched during P564F0 note initialization |
| raw189 -> P504FA -> P1B4 | Y(part+2C), pan velocity depth |
| raw506 -> P50500 -> P1B9 | Y(part+2D), unison pan-control depth |
| raw508 -> P521B9, P521D8..E5 | X(part+111) input mode and Y(part+111) amplitude base; base is max only for encoded mode020000, otherwise0 |

The scope excludes external input: `prepare` and `refreshPart` reject nonzero
raw508 rather than fabricating that graph. For admitted raw508=0 the original
amplitude base is exactly zero. This is not the part-volume coefficient.

The existing integer-byte `amplitudeVelocityWord` is reused. The new continuous
Q16 path preserves the pre-lookup accumulator fraction and the negative guard
entry from the existing version3 envelope resource. Missing guard resources,
invalid depth and note velocities outside1..127 are unavailable. MIDI velocity
zero is note-off and cannot create an active note through this interface.

The new strict private `PanModulationTable` resource contains nine original
words, distinct from agent017's six X/Y pan words. The extractor reuses DSP Lab
reconstruction/word I/O, checks all six loader receiver bindings and producer
instruction anchors, and writes private provenance hashes. No table or firmware
payload is committed. Parsing rejects malformed versions, ranges and trailing
data transactionally.

## Dynamic source and state ownership

The ordinary voice service P5648D sets N0=0, loads X2 into R0, calls P29B, and
stores the returned updated envelope high word in Y7 at P56494. It then calls
P35C and stores the LFO2 result in YC at P564A8. The matrix service P C79 runs
after these source services. `VectorSources.amplitudeEnvelope` and `.lfo2`
therefore mean original **post-matrix** Y7/YC words at the gain visit; passing
the audible adapter's double ramp or an earlier unmodified source is wrong.
Agent025 owns the envelope descriptor/init/marker state service. No accessor
to the existing zero-start `AudibleEnvelope` was added as a substitute.

Singleton allocation P533D5..D8 writes Yvoice+30=0. Paired-unison allocation
P533DE..EC writes opposite signed controls from X4923E into the two owners'
Yvoice+30 fields. `VectorSources.voiceControl` retains that original signed
word. This patch does not infer a native voice-index curve or claim complete
paired-unison allocator recovery. X1F86 fade and effective Y3A dirty remain
the original scheduler/source-callback owners' state. `prepare` is a note
initialization operation, not a per-sample operation; active raw188 edits
preserve Xvoice+23 until its actual note service runs again. The interpreter
checks that the raw188 setter preserves a preexisting voice coefficient.

The Single owner P561AA establishes bulk context and replays every receiver
through P52F75, including raw508. The earlier campaign lifecycle checker
authenticates that complete replay; a native equal-byte patch snapshot is not
equivalent. Raw10's separate P504DD/P504ED admission flag and performance
receiver scheduling must remain with their actual controller owners. This
header's pan value is the **successfully admitted P504F1..F5 result**, not a
replacement for that admission or smoothing state machine. Matrix destination
changes to part controls likewise require the destination owner's original
words rather than silently rerunning an imported byte snapshot.

## Part volume is a downstream output graph

P504B8's Y(part+29) coefficient enters P50503, which produces XE/XF according
to X46D2B and X(part+30/31). P50503 then invokes P505DC using X1F00/X1F01
output vectors and Y(part+2E..31) histories. It does not write Y7,
Y(part+111) or Xvoice+23. The Single template has ring copies at5652D/56530,
highpass at5655B/5655E, Character at5657A, and later node563C0 at565A5;
node563C0 calls50503 at563CD. This static template/code evidence rules out
folding channel/patch/expression volume into the per-voice envelope source.
Complete dynamic output-routing coefficient/history processing is separate.

The mixer handoff must use agent024's corrected connected service:
old `Trace.targets` seed the local preceding targets while **new**
`History.left/right` feed the original mixer. The earlier agent017 report's
independent persistent mixer-history interpretation is superseded. This
producer patch does not modify either mixer implementation.

## Validation and limits

Predeclared objective: exact signed24 word equality against the supplied local
OS5.1.7 instruction image, with SR ordinary non-scaling mode and seed230057.
The checker executes65536 directed/random raw setter and velocity cases,
including all integer raw endpoints and fractional Q16 values, plus all four
input-mode amplitude bases. A separate4096-case connected cohort runs actual
raw setters, original note-velocity expansion, note amplitude-velocity lookup
and B97..BD6, checking old stereo targets and all new gain/pan histories.
It alternates original singleton control0 with supplied signed controls and
uses the actual private pan resources. All483332 checked words match exactly;
maximum error is zero. This connected cohort begins after the dirty/source
callback; it does not claim source editing, two-pass rendering or full audio.

Native C++17 O2 and UBSan tests pass with Wall/Wextra/Werror/pedantic. They cover
canonical payload binding, raw ranges, resource parsing, unavailable external
mode and velocity-zero cases, direct coefficient use, binding range checks,
and note-state preservation during part edits.

The final original-instruction run has one successful MMU mapping and no
reported emulator fault. An earlier sandbox run reported shm_open failure;
its numerically passing receipt is retained as unqualified fallback evidence
and superseded by the successful-MMU run. No full two-DSP boot/audio run,
512-byte live program readback, complete LFO2/matrix implementation, complete
unison allocator, Engine integration or whole-patch parity is claimed.

Firmware SHA256:
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
Private receipts and exact compiler/run recipe are retained in campaign root
`private/ti2-completion-100/agent023/`. Generated resources and binaries used
DSP Lab `audio_workspace()` and cleanup is verified in each receipt. No
firmware, extracted tables, audio or temporary executable is retained here.
No commits, push, installation, device access or child investigator was used.
