#!/usr/bin/env python3
"""Extract private pan-modulation resource and verify TI2 raw voice bindings."""
import argparse
from pathlib import Path
from dsp_lab.firmware import read_hex_words, sign_extend
from dsp_lab.provenance import sha256, write_json
from reconstruct_dsp import reconstruct

BINDINGS = {10: 0x504ed, 90: 0x504fd, 188: 0x504f7, 189: 0x504fa,
            506: 0x50500, 508: 0x521b9}


def extract(words):
    _, memory = reconstruct(words)
    external = memory['EXTERNAL']
    program = {**external, **memory['P']}
    anchors = {0x1c2: 0x0d01bd, 0x1c4: 0x4847d, 0x1c5: 0x0114e2,
               0x5047a: 0x6a8200, 0x50481: 0x028ace,
               0x521dd: 0x200044, 0x521e5: 0x0b748f,
               0x53436: 0x0d01b9, 0x53438: 0x02b8c6,
               0x533d7: 0x02c084, 0x533d8: 0x02c0a4,
               0x56493: 0x0d029b, 0x56494: 0x5e0700,
               0x564a7: 0x0d035c, 0x564a8: 0x5e0c00}
    if any(program.get(at) != word for at, word in anchors.items()):
        raise ValueError('Unrecognized TI2 voice-control producer instructions')
    if any(external.get(0x47b52+2*raw) != callback for raw, callback in BINDINGS.items()):
        raise ValueError('Unexpected raw voice-control receiver binding')
    return [sign_extend(external[0x4847d+i], 24) for i in range(9)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command_words', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    values = extract(read_hex_words(args.command_words.read_text(), word_bits=24))
    args.output.write_text('VIRION_TI2_VOICE_CONTROL 1\n'+'\n'.join(map(str, values))+'\n')
    write_json(Path(str(args.output)+'.json'), dict(schema=1, private=True,
        source_sha256=sha256(args.command_words), resource_sha256=sha256(args.output),
        bindings={str(raw): hex(callback) for raw, callback in BINDINGS.items()},
        scope='Loader bindings plus nine original pan-modulation words; dynamic LFO/matrix/lifecycle separate'))
    print('PASS: six raw receiver bindings, producer anchors and private pan-modulation resource')


if __name__ == '__main__':
    main()
