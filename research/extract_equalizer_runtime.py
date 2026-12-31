#!/usr/bin/env python3
"""Provision private native EQ curves with the authenticated48k rate word.

The two inputs are existing authorized local resources. No firmware, curves or
live snapshots are distributed. The output and receipt must stay private.
"""
import argparse
from pathlib import Path
import struct
from dsp_lab.provenance import sha256,write_json
from reconstruct_dsp import reconstruct
from extract_classic_eq_phaser_word import recover


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command_words',type=Path)
    parser.add_argument('--phaser',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    if args.output.exists() or args.output.with_suffix('.json').exists():
        raise RuntimeError('Use a fresh private resource and receipt')
    if sha256(args.command_words)!='1fd456eb3d3f6f9ec3048a68886a84ac1f98a4ef68a9beabbccb36af06f3ae13':
        raise RuntimeError('Unknown decoded TI2 firmware')
    if sha256(args.phaser)!='229a1cb621341fcb94b3498e796673f8a29aa7bce7b1de1b3c60130be4dde87b':
        raise RuntimeError('Unknown original48k Phaser/rate resource')
    phaser=args.phaser.read_bytes()
    if len(phaser)!=32+654*3 or struct.unpack('<8I',phaser[:32])!=(0x52504856,2,48000,654,224,32,128,3):
        raise RuntimeError('Incompatible Phaser/rate layout')
    rate=int.from_bytes(phaser[32+3*256:32+3*257],'little')
    _,memory=reconstruct([int(word,16) for word in args.command_words.read_text().split()])
    curves,recipe=recover(memory)
    header=struct.pack('<8I',0x51455656,1,48000,len(curves),rate,0x50773,0,0)
    args.output.parent.mkdir(parents=True,exist_ok=True)
    args.output.write_bytes(header+curves)
    write_json(args.output.with_suffix('.json'),dict(
        scope='Static original EQ curves and existing authenticated48k generator rate word; no live snapshot or emulator in production',
        command_words_sha256=sha256(args.command_words),phaser_sha256=sha256(args.phaser),
        extractor_sha256=sha256(Path(__file__)),resource_sha256=sha256(args.output),
        original_curve_sha256=__import__('hashlib').sha256(curves).hexdigest(),recipe=recipe))


if __name__=='__main__':
    main()
