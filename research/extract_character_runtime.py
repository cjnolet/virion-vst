#!/usr/bin/env python3
"""Provision a private complete OS5.1.7 Character resource from owned inputs.

Fixed banks must be the original-instruction-generated, two-rate cohort.
No firmware, coefficients, captures or generated binary are distributed.
"""
import argparse
from pathlib import Path
import struct
from dsp_lab.provenance import sha256, write_json
from reconstruct_dsp import reconstruct
from extract_analog_boost_word import resource as analog_resource
from extract_character_widener import recover as widener_resource
from extract_character_cabinet import recover as cabinet_resource
from extract_character_vintage3 import recover as vintage3_resource
from extract_effect_presets import extract, require
from extract_biquad_denominator import FIRMWARE_SHA256


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command_words',type=Path,nargs='?')
    parser.add_argument('--firmware',type=Path,help='authenticated TI2 firmware instead of decoded command words')
    parser.add_argument('--fixed-44100',type=Path,required=True)
    parser.add_argument('--fixed-48000',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    require(not args.output.exists() and not args.output.with_suffix('.json').exists(),'Use a fresh private output')
    require(bool(args.command_words)!=bool(args.firmware),'Supply decoded command words or firmware')
    if args.command_words:
        require(sha256(args.command_words)=='1fd456eb3d3f6f9ec3048a68886a84ac1f98a4ef68a9beabbccb36af06f3ae13','Unexpected decoded firmware')
        _,memory=reconstruct([int(word,16) for word in args.command_words.read_text().split()])
        provenance=dict(firmware_sha256=FIRMWARE_SHA256,command_words_sha256=sha256(args.command_words))
    else:
        require(sha256(args.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
        _,_,memory,provenance=extract(args.firmware.read_bytes())
    expected=('6401573d37c6328d825e1824a62f84ba948f5efd0125c43c87cc2db2ef2ba880',
              'e2cf65de98215f3e46550e44ec891af6762a3965513c4de4f8e11eced33ad5b6')
    banks=(args.fixed_44100,args.fixed_48000)
    for path,digest in zip(banks,expected):require(sha256(path)==digest,'Unexpected original fixed coefficient bank')
    analog=analog_resource(memory)
    widener,_=widener_resource(memory);cabinet,_=cabinet_resource(memory);empty=vintage3_resource(memory)
    choice=struct.pack('<10I',empty['wrapper'],empty['body'],len(empty['ports']),int(empty['empty']),*empty['ports'],0,0)
    payload=analog+b''.join(path.read_bytes() for path in banks)+widener+cabinet+choice
    header=(0x52484356,1,64+len(payload),len(analog),272,len(widener),len(cabinet),40,2,9,282,225,226,64,6,0)
    data=struct.pack('<16I',*header)+payload
    args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_bytes(data)
    write_json(args.output.with_suffix('.json'),dict(
        **provenance,schema='virion-native-character-v1',fixed_bank_sha256=list(expected),
        extractor_sha256=sha256(Path(__file__)),resource_sha256=sha256(args.output),bytes=len(data),
        scope='Original static Character0..8 kernels/resources; original runtime table epochs, selector/program ownership and scheduling are not established by this resource'))


if __name__=='__main__':main()
