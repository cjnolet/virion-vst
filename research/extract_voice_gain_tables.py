#!/usr/bin/env python3
"""Extract private TI2 X/Y:$B43..$B45 pan words from owned loader commands.

The output is private firmware-derived data. No coefficients are embedded in
this script or the native implementation. DSP Lab owns sparse memory/word I/O.
"""
import argparse
from pathlib import Path
from dsp_lab.firmware import read_hex_words, sign_extend
from dsp_lab.provenance import sha256, write_json
from reconstruct_dsp import reconstruct


def extract(words):
    _, memory = reconstruct(words)
    # Identify the producer before extracting its independently addressed X/Y.
    program = memory['P']
    if program.get(0xb97) != 0x0b70c5 or program.get(0xbaa) != 0x0bc460:
        raise ValueError('Unexpected TI2 voice-gain instruction image')
    result=[]
    for address in range(0xb43,0xb46):
        for space in ('X','Y'):
            if address not in memory[space]:
                raise ValueError('Missing private pan coefficient')
            result.append(sign_extend(memory[space][address],24))
    return result


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command_words',type=Path)
    parser.add_argument('output',type=Path)
    args=parser.parse_args()
    words=read_hex_words(args.command_words.read_text(),word_bits=24)
    values=extract(words)
    args.output.parent.mkdir(parents=True,exist_ok=True)
    args.output.write_text('VIRION_TI2_VOICE_GAIN 1\n'+'\n'.join(str(v) for v in values)+'\n')
    write_json(Path(str(args.output)+'.json'),dict(schema=1,source_sha256=sha256(args.command_words),
        resource_sha256=sha256(args.output),producer='P:B97..BD6',private=True,
        scope='Six original X/Y pan coefficient words; no native Engine binding'))


if __name__=='__main__':main()
