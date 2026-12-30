# Explicit Single identity observations

`comparison/reference/single_identity_context.cpp` sends the actual Single
command `F0 00 20 33 01 10 73 00 7A 00 F7`, allows the pending preset to
settle, requests globals with command35, and requires the actual PAGE_D73,
part0, parameter7A, value0 response. It then observes both genuine original
DSPs before notes, after two notes, after controllers and after note releases.
The observer runs on each DSP thread and reads registers/memory only. These
bounded callbacks are not instruction-retirement observations.

At44100 and48000Hz, both cores retained all16 expanded part descriptor
identities100000..10000F through all four epochs. X54136 was100000,
Y48467 was52F89 and Y16 was1 throughout; Y48293 was0 on core0 and8000 on
core1. X53C5E was0 at each bounded callback, which does not establish the intervening
queue history. R1 and the loaded descriptor varied with the executing work.
Therefore identity>=100000 cannot be excluded from required Single behavior.
These observed words are analysis evidence, never initialization resources.

The existing `research/capture_rate_context.py` adapter accepts `--observer`
for this TI2-specific source. The compile/link recipe derives from the
previously qualified `virion-poly-glide-banks/private/preset-control-semantics/
reference-readback-cli.json`; its exact argv and hash, original/diagnostic
header hashes, binary and library hashes are retained in private receipts.
The diagnostic header uses the existing read-only Device accessor overlay.

Private evidence lives under `private/ti2-completion-100/agent095/
single-identity-first/`. Each rate had exactly two genuine MMU mappings,
zero emulator faults and finite positive note audio energy. No audio fidelity
or hardware claim is made. DSP Lab workspaces removed the observer binary,
object, generated header and recipe after completion. The receipt geometry
and raw24-bit bounds are validated by the adapter.
