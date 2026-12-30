#!/usr/bin/env python3
"""Extract the private TI2 resource heap initializer and unused free-table epoch."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract

def recover(memory):
    def get(at):return memory['EXTERNAL'][at]
    expected={0x53c3b:0x60f400,0x53c3f:0x47f400,0x53c42:0x46f400,0x53b8c:0x637000,0x53c24:0x66f000}
    if any(get(at)!=value for at,value in expected.items()):raise ValueError('Resource helper anchors differ')
    base,limit=get(0x53b03),get(0x53b05)
    first,size=get(0x53c40),get(0x53c43)
    if base!=get(0x53c3c) or base!=0x53983 or limit!=0x53b03 or first+size!=0xc0000:raise ValueError('Unexpected original resource geometry')
    words=[base,limit,first,size,get(base-2),get(base-1)]+[get(base+i) for i in range(384)]
    header=(0x52434d56,1,192,6,0x53c3b,0x53b8c,0xdb5,0xd802c1)
    return struct.pack('<8I',*header)+b''.join((w&0xffffff).to_bytes(3,'little') for w in words)

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    if a.output.exists():raise ValueError('Use a fresh private resource output')
    _,_,memory,provenance=extract(a.firmware.read_bytes());a.output.write_bytes(recover(memory))
    write_json(a.output.with_suffix('.json'),dict(**provenance,scope='Private loader free-table epoch and original P53C3B constants; not a live snapshot',resource_sha256=sha256(a.output),bytes=a.output.stat().st_size))
if __name__=='__main__':main()
