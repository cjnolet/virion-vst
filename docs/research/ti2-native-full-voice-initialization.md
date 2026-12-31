# Native full-register voice initialization

`canonical_full_voice_initialization::process` composes native P564CB,
P56006, P56030, P56046 and P56052. These initialize a physical voice, allocate
and retain expanded/packed voice state, and load/save that state through the
actual temporary bank. The same native call tree initializes oscillator pitch,
noise, filter/velocity state, envelopes, physical LFOs and shared LFOs.

The dependency closure extends the existing voice/LFO initializer with explicit
entry return-stack and loop-address context. Each recovered JSR pushes its
actual return PC; tail calls add no frame. Typed children that require unknown
context reject. Registers, dependency state and ordered journals commit
together, including late child failures, missing words and capacity failures.
No original firmware is executed by the native implementation.

The full-state comparison covers 2,560 original entry visits and
2,684,431,360 exact complete P/X/Y RAM and returned-register checks in each of
O2 and UBSan. The context comparison covers another 128 entry visits,
134,221,568 exact checks and 930 original nested-call witnesses per profile.
It observes all six matrix and five physical/shared-LFO callers, including
entry PC, SC5/SP, SSH words, LA and complete RTS; its maximum observed stack
is seven frames. These comparisons use retained, provenance-verified
`DSP56K_FORCE_INTERPRETER` archives and genuine MMU memory.

The variant fixtures exercise the seven recovered LFO waveform paths, voice
trigger/peer modes and packed-state operations. Matrix producer callbacks in
that cohort use the declared literal-RTS profile. The context cohort likewise
uses authenticated RTS source bodies to isolate call transport. Neither is a
claim that every active matrix producer has been joined to full voice creation.
Each component visit starts from its declared original pre-visit RAM. This is
not an independently retained full program/note/frame playback comparison.

The receiver-registry oracle was rerun after the context extension: 512 aliases,
131,072 scenarios and 326,673,835 exact checks, zero error. The ordinary
production renderer remains unchanged; removing its remaining approximations
still requires native program/event dispatch, graph composition and activation.

```sh
python research/check_canonical_full_voice_initialization.py \
  --force-interpreter --context \
  --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/provenance-verified-interpreter-build \
  --output /private/fresh-receipt.json
```

Omit `--context` for the initialization/storage variants. Add `--ubsan` for
sanitization. Interpreter archives must match their retained build provenance;
missing provenance or MMU setup failures reject the comparison.
