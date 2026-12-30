#!/usr/bin/env python3
"""Extract private ordinary envelope/expanded templates from the owned TI2 loader."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract
from extract_control_receivers import recover as receivers,resource as receiver_resource

CALLBACKS={54:0x4f40c,55:0x4f4a5,56:0x4f4a8,57:0x4f4b4,58:0x4f4b8,
59:0x4f400,60:0x4f43f,61:0x4f447,62:0x4f451,63:0x4f49d,
336:0x4f41d,337:0x4f4bf,338:0x4f4c2,339:0x4f4ce,340:0x4f4d0,
341:0x4f42e,342:0x4f4d5,343:0x4f4d8,344:0x4f4e4,345:0x4f4e6}

def recover(memory):
    external=memory['EXTERNAL'];program={**external,**memory['P']}
    anchors={0x4f401:0x18b400,0x4f402:0x4694c,0x4f48c:0x03099e,
             0x52f53:0x61f400,0x52f54:0x45c80,0x52f63:0x62f400,0x52f64:0x45c80,
             0x56046:0x62f400,0x56047:0xb59,0x5604e:0x425a00}
    if any(program.get(a)!=w for a,w in anchors.items()):raise ValueError('Unrecognized original part/expanded layout')
    rows=receivers(memory)
    if any(rows[i]['callback']!=pc for i,pc in CALLBACKS.items()):raise ValueError('Envelope receiver identity mismatch')
    values=[]
    for at,count in ((0x4694c,33),(0x4696d,37),(0x46d05,33)):
        row=[external[at+i] for i in range(count)]
        if any(v>0x7fffff for v in row):raise ValueError('Unexpected envelope curve domain')
        values.extend(row)
    for bank in range(4):
        for stage in range(6):
            at=0xc00+6*bank+stage;values.extend((memory['X'][at],memory['Y'][at]))
    for at in range(0xb12,0xb1a):values.extend((memory['X'][at],memory['Y'][at]))
    header=struct.pack('<8I',0x4f435056,1,33,37,33,4,6,8)
    body=b''.join((v&0xffffff).to_bytes(3,'little') for v in values)
    expanded=b''.join((external[0x45c80+i]&0xffffff).to_bytes(3,'little') for i in range(59))
    return header+body,expanded,receiver_resource(rows)

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('firmware',type=Path);ap.add_argument('--output',type=Path,required=True);a=ap.parse_args()
    if a.output.exists():raise ValueError('Use a fresh private directory')
    _,_,memory,origin=extract(a.firmware.read_bytes());data,expanded,metadata=recover(memory);a.output.mkdir(parents=True)
    for name,payload in [('part.bin',data),('expanded.bin',expanded),('receivers.bin',metadata)]: (a.output/name).write_bytes(payload)
    write_json(a.output/'receipt.json',dict(**origin,scope='Private original ordinary envelope and external expanded templates; loader snapshot only',extractor_sha256=sha256(Path(__file__)),resources={p.name:sha256(p) for p in a.output.glob('*.bin')}))
if __name__=='__main__':main()
