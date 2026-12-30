#!/usr/bin/env python3
"""Verify the supplied original destination1/raw91 receiver identity.

This checks the loader binding, not a native label or a whole audio claim.
"""
import argparse
from pathlib import Path
from dsp_lab.firmware import read_hex_words
from dsp_lab.provenance import sha256, write_json
from reconstruct_dsp import reconstruct


def check(memory):
    external = memory['EXTERNAL']
    program = {**external, **memory['P']}
    anchors = {0x51d5f: 0x56f400, 0x51d60: 0x48213,
               0x51d6b: 0x6ae200, 0x51d6f: 0x46da00,
               0x51d9f: 0x0a7092, 0x51da0: 0xd5,
               0x504b3: 0x02a4ae, 0x504bc: 0x0d0233}
    if any(program.get(address) != value for address, value in anchors.items()):
        raise ValueError('Unrecognized original destination assignment/volume layout')
    value = external[0x48213 + 1]
    if value != 0x47b51 + 2 * 91 or external[value + 1] != 0x504b3:
        raise ValueError('Original destination1 does not bind raw91/P504B3')
    return dict(destination=1, raw_ordinal=91, value_address=value,
                descriptor=value + 1, callback=external[value + 1],
                target_descriptor_offset=0xd5)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command_words', type=Path)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    if args.output.exists():
        raise ValueError('Use a fresh private receipt')
    _, memory = reconstruct(read_hex_words(args.command_words.read_text(), word_bits=24))
    binding = check(memory)
    write_json(args.output, dict(schema='virion-matrix-target-binding-v1', passed=True,
        command_sha256=sha256(args.command_words), checker_sha256=sha256(Path(__file__)),
        binding=binding, scope='Original loader destination descriptor identity; independent of live audio'))
    print('PASS: original destination1 -> raw91 -> P504B3, retained target descriptor X:$D5')


if __name__ == '__main__':
    main()
