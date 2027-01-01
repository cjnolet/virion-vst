#!/usr/bin/env python3
"""Add optional private inverse5 to a complete V5 envelope resource.

Firmware and derived resources stay local. This changes no existing core
word, source clock, preset field or automatic runtime profile.
"""
import argparse
from pathlib import Path
from dsp_lab.provenance import sha256, write_json
from extract_effect_presets import extract
from extract_lfo_word_resources import recover

FIRMWARE_SHA256 = "8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a"

def upgrade(core: bytes, memory) -> bytes:
    header = b"VirionEnvelopeTables 5 37\n"
    if not core.startswith(header) or not core.endswith(b"\n") or b"lfoSawInverse" in core:
        raise ValueError("A complete newline-terminated V5 resource is required")
    words = recover(memory).split()
    if words[:2] != ["VirionLfoWords", "4"]:
        raise ValueError("Unexpected maintained LFO extractor format")
    exponential = list(map(int, words[131:241]))
    inverse = list(map(int, words[241:246]))
    tokens = core.decode("ascii").split()
    at = tokens.index("lfoExponential")
    if list(map(int, tokens[at + 1:])) != exponential:
        raise ValueError("V5 exponential words differ from the authenticated image")
    if len(inverse) != 5 or any(not -8388608 <= value <= 8388607 for value in inverse):
        raise ValueError("Invalid original inverse words")
    prefix = core.replace(header, b"VirionEnvelopeTables 6 37\n", 1)
    if prefix.replace(b"VirionEnvelopeTables 6 37\n", header, 1) != core:
        raise ValueError("Existing resource bytes changed")
    return prefix + b"lfoSawInverse\n" + (" ".join(map(str, inverse)) + "\n").encode("ascii")

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("firmware", type=Path)
    p.add_argument("envelope_v5", type=Path)
    p.add_argument("output", type=Path)
    a = p.parse_args()
    metadata = Path(str(a.output) + ".json")
    if a.output.exists() or metadata.exists():
        p.error("Use fresh private output and metadata paths")
    if sha256(a.firmware) != FIRMWARE_SHA256:
        p.error("Unrecognized firmware")
    _, _, memory, origin = extract(a.firmware.read_bytes())
    data = upgrade(a.envelope_v5.read_bytes(), memory)
    a.output.write_bytes(data)
    write_json(metadata, dict(profile="Optional-LfoSaw-V6", origin=origin,
        v5_sha256=sha256(a.envelope_v5), v6_sha256=sha256(a.output),
        extractor_sha256=sha256(__file__), core_bytes_preserved=True,
        scope="Static private extraction only; no source-clock or runtime activation"))

if __name__ == "__main__":
    main()
