#!/usr/bin/env python3
"""Check the supplied TI2 loader's performance-source/receiver bindings.

No extracted image or lookup data is committed. Output is a private provenance
receipt, separate from the original-instruction differential executable.
"""
import argparse
from pathlib import Path

from dsp_lab.provenance import sha256, write_json
from extract_effect_presets import extract

CONTROLLERS = (1, 2, 3, 4, 6, 8, 9, 11, 12, 13, 14, 15, 16, 64, 65, 66)


def check(memory):
    external = memory['EXTERNAL']
    program = {**external, **memory['P']}
    anchors = {0x51bb7: 0x56f400, 0x51bb8: 0x481eb,
               0x51bc3: 0x6ae200, 0x51bc7: 0x205a00,
               0x51b15: 0x4e8500, 0x51b16: 0x0b7486,
               0x51b17: 0xb3, 0xcb9: 0x247e51,
               0xcba: 0x610444, 0xcbb: 0x202132,
               0xcbc: 0x6c0440, 0xcbe: 0x5e0500}
    # Internal P overlays EXTERNAL; reconstructed internal words are in P.
    if any(program.get(address) != word for address, word in anchors.items()):
        raise ValueError('Unrecognized source selection/notification instruction layout')
    rows = []
    for source, cc in enumerate(CONTROLLERS, 3):
        address = external[0x481eb + source]
        if address != 0x47b51 + 2 * cc:
            raise ValueError(f'Unexpected source{source} to controller mapping')
        rows.append(dict(source=source, controller=cc,
                         value_address=address, descriptor=address + 1))
    expected = {7: 0x5049a, 8: 0x519b5, 11: 0x504a5}
    for cc, callback in expected.items():
        if external[0x47b52 + 2 * cc] != callback:
            raise ValueError(f'Unexpected CC{cc} receiver binding')
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('firmware', type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    if args.output.exists():
        raise ValueError('Use a fresh private receipt')
    _, _, memory, provenance = extract(args.firmware.read_bytes())
    rows = check(memory)
    write_json(args.output, dict(schema='virion-performance-controller-bindings-v1',
        **provenance, checker_sha256=sha256(Path(__file__)), passed=True,
        controller_sources=len(rows), bindings=rows,
        scope='Loader source/receiver identity only; lifecycle, live code mutations and whole audio are separate.'))
    print(f'PASS: {len(rows)} original source bindings and CC7/8/11 callbacks')


if __name__ == '__main__':
    main()
