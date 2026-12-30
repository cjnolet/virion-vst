#!/usr/bin/env python3
"""Extract original private P595BD tables from SHA-identified owned TI2 firmware."""
import argparse
from pathlib import Path
import struct
from dsp_lab.provenance import sha256, write_json
from extract_effect_presets import extract, require

FIRMWARE_SHA256='8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a'
HEADER=(0x44425654,1,26,129,129,2,0,0)

def resource(memory):
    data=memory['EXTERNAL']
    anchors={0x595b7:0x595bd,0x595bd:0x60db00,0x595c7:0x59990,
             0x595d9:0xd1a,0x595ed:0x4d3ca7,0x595f0:0x0ae480}
    require(all(data.get(a)==v for a,v in anchors.items()),'Unexpected original denominator code')
    words=[data[0x59990+i] for i in range(26*129)]
    words.extend(data[0x5a6aa+i] for i in range(129))
    words.extend(data[0x4f059+i] for i in (0,4))
    return struct.pack('<8I',*HEADER)+b''.join(w.to_bytes(3,'little') for w in words)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('firmware',type=Path)
    parser.add_argument('--output',required=True,type=Path)
    args=parser.parse_args()
    require(not args.output.exists(),'Output must be fresh/private')
    require(sha256(args.firmware)==FIRMWARE_SHA256,'Unrecognized original TI2 firmware hash')
    _,_,memory,provenance=extract(args.firmware.read_bytes())
    payload=resource(memory)
    args.output.mkdir(parents=True)
    path=args.output/'denominator-tables.bin';path.write_bytes(payload)
    write_json(args.output/'receipt.json',dict(provenance,resource_sha256=sha256(path),
        resource_bytes=len(payload),extractor_sha256=sha256(Path(__file__)),
        scope='Original lookup surface and rate words; no sampled coefficient fixtures'))
    print('Extracted original denominator lookup resource; private payload retained at requested output')

if __name__=='__main__':main()
