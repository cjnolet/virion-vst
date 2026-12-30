#!/usr/bin/env python3
"""Extract the user's private original AMP descriptor template; never publish output."""
import argparse
from pathlib import Path
from reconstruct_dsp import reconstruct


def extract(words):
    _, memory = reconstruct(words)
    def signed(value):
        return value - 0x1000000 if value & 0x800000 else value
    rows = ['VirionAmpDescriptors 1']
    for addresses in (range(0xc00, 0xc06), range(0xb12, 0xb1a)):
        rows.extend(f"{signed(memory['X'][a])} {signed(memory['Y'][a])}" for a in addresses)
    return '\n'.join(rows) + '\n'


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command_words', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    args.output.write_text(extract([int(x, 16) for x in args.command_words.read_text().split()]))
