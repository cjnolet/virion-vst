# Native two-buffer input frame

`ti2_canonical_input_frame.hpp` implements the original P5213E service by
composing the maintained P505DC mixer twice. It consumes the actual input
descriptors, source buffers, gain/history words and caller modifiers. It
preserves the original early returns, saved R1 word, M6 save/restore, and final
N6 value. No substitute input or gain curve is supplied.

The input-mixer API now exposes its existing P55435 descriptor body. Its
argument lookup uses the shared DSP56300 address calculation, including a
descriptor that crosses a circular boundary. The other mixer entries retain
their existing dispatch. Unknown descriptor callbacks, missing samples or
resources, and journal exhaustion reject the complete two-buffer call.

The original comparison passes 768 declared ordinary-mode scenarios and
805,329,408 exact checks under UBSan. The cohort includes 274 active frames,
55 excluded frames, 55 disabled frames, 151 constant-gain channel visits,
397 ramp channel visits, and 16,417 nonzero output stores. The remaining
384 scenarios call P55435 directly. Full physical P/X/Y and R/N/M, data and
accumulators agree exactly; original SP/SC, LA/LC and pending interrupts are
checked separately.

The native frame contract also checks allocation-free processing, both histories,
M6 restoration, late missing samples, unknown second descriptors, capacity
rollback and modulo argument lookup. The existing input-mixer and postmix
contracts pass with the composed frame. The frame contract is part of
`ti2-completion-test`.

Run the comparison with the pinned DSP Lab dependency and matching verified
interpreter archives:

```sh
python research/check_canonical_program_supervisor.py --input-frame \
  --force-interpreter --ubsan --firmware /private/Access-Virus-TI.bin \
  --original-source /private/gearmulator \
  --original-build /private/provenance-verified-interpreter-build \
  --output /private/fresh-input-frame.json
```

This is a native component, not ordinary Engine activation or full external-input
hardware qualification. The remaining main-loop program builder, wait/event
services and executing resource owner still require integration. Frontend
coverage and its failing complete-mapping gate remain unchanged. See
[the validation receipt](../validation/ti2-native-input-frame.json).
