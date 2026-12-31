#!/usr/bin/env python3
"""Upgrade a private v4 envelope file with the authenticated TI2 LFO curve.

Only the header version changes in the existing core bytes. No firmware
execution occurs. Keep the output and extracted curve private.
"""
import argparse
from pathlib import Path
from dsp_lab.provenance import sha256, write_json
from reconstruct_dsp import reconstruct
from extract_lfo_word_resources import COMMAND_SHA256, recover


def upgrade(core: bytes, memory) -> bytes:
    header = b"VirionEnvelopeTables 4 37\n"
    if not core.startswith(header) or not core.endswith(b"\n"):
        raise ValueError("An existing complete newline-terminated v4 envelope file is required")
    if b"lfoExponential" in core:
        raise ValueError("Envelope file already has an LFO curve")
    words = recover(memory).split()
    if words[:2] != ["VirionLfoWords", "4"]:
        raise ValueError("Unexpected maintained LFO extractor format")
    curve = list(map(int, words[131:241]))
    if len(curve) != 110 or any(not -8388608 <= v <= 8388607 for v in curve):
        raise ValueError("Invalid exact LFO curve")
    prefix = core.replace(header, b"VirionEnvelopeTables 5 37\n", 1)
    result = prefix + b"lfoExponential\n" + (" ".join(map(str, curve)) + "\n").encode("ascii")
    if result[:len(core)].replace(b"VirionEnvelopeTables 5 37\n", header, 1) != core:
        raise ValueError("Existing envelope core bytes changed")
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("command_words", type=Path)
    p.add_argument("envelope_v4", type=Path)
    p.add_argument("output", type=Path)
    args = p.parse_args()
    if args.output.exists() or args.output.with_suffix(args.output.suffix+".json").exists():
        p.error("Use fresh private output and metadata paths")
    if sha256(args.command_words) != COMMAND_SHA256:
        p.error("command.words is not the authenticated TI2 loader stream")
    core = args.envelope_v4.read_bytes()
    _, memory = reconstruct([int(x,16) for x in args.command_words.read_text().split()])
    data = upgrade(core, memory)
    args.output.write_bytes(data)
    write_json(args.output.with_suffix(args.output.suffix+".json"), {
        "profile": "CurrentMain-LfoV5", "scope": "Native loader extraction; no firmware execution",
        "command_words_sha256": COMMAND_SHA256, "v4_sha256": sha256(args.envelope_v4),
        "v5_sha256": sha256(args.output), "core_bytes_preserved": True,
        "extractor_sha256": sha256(__file__)})


if __name__ == "__main__":
    main()
