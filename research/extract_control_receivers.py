#!/usr/bin/env python3
"""Extract private TI2 OS5.1.7 raw receiver bindings from owned firmware.

The binary contains descriptor callback identities and eligibility, not code.
Its private provenance manifest records source hashes. This is the loader-state
map: later runtime callback/code mutations require independent observations.
"""
import argparse
from pathlib import Path
import struct

from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract

COUNT,VALUE_BASE,MODE,SPECIAL=512,0x47b51,153,0x4fc0b
HEADER=(0x52544356,1,COUNT,VALUE_BASE,MODE,SPECIAL,0x7f0000,0)


def recover(memory):
    external=memory['EXTERNAL']
    program={**external,**memory['P']}
    anchors={0x51a10:0x47da00,0x51a15:0x07e08f,0x51af0:0x224f00,
             0x51af2:SPECIAL,0x51afc:0x0a718e}
    if any(program.get(address)!=word for address,word in anchors.items()):
        raise ValueError('Unexpected TI2 receiver/special-context instruction layout')
    rows=[]
    for ordinal in range(COUNT):
        try:
            value=external[VALUE_BASE+2*ordinal]
            callback=external[VALUE_BASE+2*ordinal+1]
            first=program[callback]
        except KeyError as error:
            raise ValueError('Incomplete TI2 receiver image') from error
        if not 0<=value<=0xffffff or not 0<callback<=0xfffff or not 0<=first<=0xffffff:
            raise ValueError('Invalid TI2 receiver word/address')
        descriptor=VALUE_BASE+2*ordinal+1
        rows.append(dict(ordinal=ordinal,descriptor=descriptor,callback=callback,
                         eligible=first!=0,special_descriptor=descriptor==SPECIAL))
    if rows[MODE]['callback']!=0x51afb or rows[MODE]['eligible']:
        raise ValueError('Unexpected TI2 Control Smooth mode receiver')
    return rows


def resource(rows):
    if len(rows)!=COUNT or any(row['ordinal']!=i for i,row in enumerate(rows)):
        raise ValueError('Expected complete canonical TI2 receiver order')
    words=[*HEADER]
    for i,row in enumerate(rows):
        if row['descriptor']!=VALUE_BASE+2*i+1 or not 0<row['callback']<=0xfffff or type(row['eligible']) is not bool:
            raise ValueError('Invalid canonical TI2 receiver binding')
        words += [row['callback'],int(row['eligible'])]
    return struct.pack('<'+str(len(words))+'I',*words)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('firmware',type=Path)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    if args.output.exists() or args.output.with_suffix(args.output.suffix+'.json').exists():
        raise ValueError('Use a fresh private output and provenance path')
    _,_,memory,provenance=extract(args.firmware.read_bytes())
    rows=recover(memory)
    args.output.parent.mkdir(parents=True,exist_ok=True)
    args.output.write_bytes(resource(rows))
    write_json(args.output.with_suffix(args.output.suffix+'.json'),dict(
        schema='virion-ti2-control-receivers-v1',**provenance,
        extractor_sha256=sha256(Path(__file__)),resource_sha256=sha256(args.output),
        receivers=COUNT,eligible=sum(row['eligible'] for row in rows),
        distinct_callbacks=len({row['callback'] for row in rows}),
        canonical_special_descriptors=sum(row['special_descriptor'] for row in rows),
        scope='Loader-state bindings only; no original code/lookup samples in resource, no runtime mutation or cadence qualification'))
    print(f'Extracted {COUNT} private receiver bindings; {sum(row["eligible"] for row in rows)} eligible')


if __name__=='__main__':main()
