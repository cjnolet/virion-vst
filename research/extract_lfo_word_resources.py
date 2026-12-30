#!/usr/bin/env python3
"""Extract authenticated private LFO curves and custom atlas; keep output private."""
import argparse
from pathlib import Path
from reconstruct_dsp import reconstruct
from dsp_lab.provenance import sha256

COMMAND_SHA256 = "1fd456eb3d3f6f9ec3048a68886a84ac1f98a4ef68a9beabbccb36af06f3ae13"


def extract(words):
    _, memory = reconstruct(words)
    return recover(memory)


def recover(memory):
    values = memory['EXTERNAL']
    result = ['VirionLfoWords 4']
    for address in [*range(0x40082, 0x40103), *range(0x4696d, 0x469db), *range(0x48481,0x48486), *range(0x40002,0x40082), *range(0x40000,0x453be)]:
        word = values[address]
        result.append(str(word - 0x1000000 if word & 0x800000 else word))
    return '\n'.join(result) + '\n'


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command_words', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    if sha256(args.command_words) != COMMAND_SHA256:
        parser.error('command.words is not the authenticated TI2 loader stream')
    args.output.write_text(extract([int(x, 16) for x in args.command_words.read_text().split()]))
