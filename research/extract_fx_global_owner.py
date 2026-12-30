#!/usr/bin/env python3
"""Extract authenticated private FX global bootstrap words; keep output local."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256

def resource(memory):
    p={**memory['EXTERNAL'],**memory['P']};y=memory['Y'];e=memory['EXTERNAL']
    require([p[0x53111+i] for i in range(11)]==[0x5ef000,0x4a,0x5ff000,0x4b,0x200010,0x20000a,0x5c7000,0x4a,0x5d7000,0x4b,0xc],'Unexpected global ADD/ADDR service')
    require(p[0x5310f]==0xbf080 and p[0x53110]==0x5317b,'Unexpected musical-service predecessor')
    require([p[0x59364+i] for i in range(14)]==[0x5ef000,0x4a,0x5ff000,0x4b,0x204a00,0x06c410,3,0x545a10,0x555a0a,0x5c7000,0x4a,0x5d7000,0x4b,0xae580],'Unexpected shared random vector node')
    require(e[0x54146]==0x10000 and y[0x4a]==y[0x4b]==0x400000,'Unexpected bootstrap marker/random pair')
    words=[e[0x54146],y[0x4a],y[0x4b],e[0x58eea]]
    return struct.pack('<8I',0x4f475846,1,0x54146,0x4a,0x4b,0x53111,0x59360,4)+b''.join(v.to_bytes(3,'little') for v in words)

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    require(not a.output.exists(),'Use fresh output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
    _,_,memory,origin=extract(a.firmware.read_bytes());a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(resource(memory))
    write_json(a.output.with_suffix(a.output.suffix+'.json'),dict(**origin,resource_sha256=sha256(a.output),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
