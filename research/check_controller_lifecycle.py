#!/usr/bin/env python3
"""Check TI2 Single replay and channel-mode ownership in user-supplied firmware.

This is loader/instruction identity evidence, not a whole-instrument capture.
"""
import argparse
from pathlib import Path
from dsp_lab.provenance import sha256, write_json
from extract_effect_presets import extract


def check(memory):
    external = memory['EXTERNAL']
    program = {**external, **memory['P']}
    # Actual Single owner establishes its own bulk context, then invokes the
    # unconditional descriptor scanner; it does not compare prior program bytes.
    anchors = {
        0x561bf: 0x697000, 0x561c0: 0x481a6,
        0x561c1: 0x5f7000, 0x561c2: 0x481a7,
        0x561cb: 0x0bf080, 0x561cc: 0x52f75,
        0x561d4: 0x4c7000, 0x561d5: 0x481a6,
        0x52f7a: 0x46da00, 0x52f7f: 0x60d200,
        0x52f80: 0x44f400, 0x52f81: 0x52f89,
        0x52f87: 0x0be080, 0x52f88: 0x050fcd,
        0x519b0: 0, 0x519b1: 0xc,
        0x53629: 0, 0x5362a: 0x0d021e,
        0x5362c: 0x0bf080, 0x5362d: 0x536e1,
        0x5362e: 0x0bf080, 0x5362f: 0x5332b,
        0x53630: 0x0af080, 0x53631: 0x543b2,
        0x535df: 0, 0x535e0: 0x0d021e,
        0x535e7: 0x0bf080, 0x535e8: 0x536f1,
        0x535e9: 0x0bf080, 0x535ea: 0x5332b,
        0x535ec: 0x245503, 0x535ed: 0x05a408,
        0x535ee: 0x200045, 0x535ef: 0x05a44f,
    }
    for address, word in anchors.items():
        if program.get(address) != word:
            raise ValueError(f'Unrecognized lifecycle instruction at {address:x}')
    channel_modes = {120: 0x53629, 121: 0x519b0, 123: 0x535df}
    for cc, callback in channel_modes.items():
        if external[0x47b52 + 2 * cc] != callback:
            raise ValueError(f'Unexpected CC{cc} callback')
    sources = [(192, 0x51b99), (195, 0x51b9e), (200, 0x51ba3),
               (231, 0x51ba8), (234, 0x51bad), (237, 0x51bb2)]
    for parameter, callback in sources:
        if external[0x47b52 + 2 * parameter] != callback:
            raise ValueError(f'Unexpected matrix source descriptor {parameter}')
    if external[0x47b52 + 2 * 512] != 0x52f89:
        raise ValueError('Missing full Single replay sentinel')
    return dict(channel_modes=channel_modes, source_descriptors=[x[0] for x in sources],
                replay_descriptors=512, passed=True,
                scope='Original loader and instruction identities; no boot/audio or complete note allocator equivalence claim')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('firmware', type=Path)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    if args.output.exists():
        raise ValueError('Use a fresh receipt')
    _, _, memory, provenance = extract(args.firmware.read_bytes())
    result = check(memory)
    write_json(args.output, dict(**result, **provenance, checker_sha256=sha256(Path(__file__))))
    print('PASS: actual Single bulk replay, all six source descriptors, CC120/121/123 ownership')


if __name__ == '__main__':
    main()
