#!/usr/bin/env python3
"""Extract private original pitch/noise initializer resources; keep output private."""
import argparse
from pathlib import Path
from dsp_lab.provenance import sha256
from reconstruct_dsp import reconstruct
from extract_lfo_word_resources import COMMAND_SHA256


def extract(words):
    _, memory = reconstruct(words)
    program = {**memory['EXTERNAL'], **memory['P']}
    anchors = {0x53104: 0x00000c, 0x4fb02: 0x0a71ce, 0x4fb03: 0x111,
               0x4fd85: 0x0239de, 0x4fa95: 0x0a70d5, 0x4fa96: 0x2b}
    if any(program.get(a) != w for a, w in anchors.items()):
        raise ValueError('Unknown original initializer instruction anchors')
    values = {**memory['EXTERNAL'], **memory['Y']}
    rows = [(a, values[a]) for a in range(0x46900, 0x46e00) if a in values]
    return 'VirionOscillatorInit 1 '+str(len(rows))+'\n'+''.join(
        f'{address} {value-0x1000000 if value&0x800000 else value}\n'
        for address, value in rows)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command_words', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    if sha256(args.command_words) != COMMAND_SHA256:
        parser.error('Not the authenticated original TI2 loader')
    args.output.write_text(extract([int(w, 16) for w in args.command_words.read_text().split()]))
