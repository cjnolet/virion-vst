#!/usr/bin/env python3
"""Prove the owned TI2 raw53 Split callback and its two-pass dispatch anchors."""
import argparse
from pathlib import Path
from dsp_lab.firmware import read_hex_words
from dsp_lab.provenance import sha256, write_json
from reconstruct_dsp import reconstruct

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command_words',type=Path)
    parser.add_argument('report',type=Path)
    args=parser.parse_args()
    _,memory=reconstruct(read_hex_words(args.command_words.read_text(),word_bits=24))
    external=memory['EXTERNAL'];internal=memory['P']
    assert [external[0x46ad0+i] for i in range(4)]==[0xa92,0xac5,0xa91,0x50201]
    assert external[0x47bbc]==0x4ff5c
    assert external[0x4ff68]==0x4ce000 and external[0x4ff6b]==0x028184
    assert internal[0xb92]==0x50444
    assert external[0x5044c]==0x0d0b93 and external[0x5045b]==0x0d0b93
    write_json(args.report,dict(schema=1,source_sha256=sha256(args.command_words),
        raw_parameter=53,raw_value=3,route='Split',graph='P50201',dispatch='B8A/P50444',
        ordinary_tail_calls=2,history_offsets=[36,39],
        scope='Static original loader/dispatch identity; no live-preset or full-audio claim'))

if __name__=='__main__':main()
