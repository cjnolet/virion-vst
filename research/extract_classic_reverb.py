#!/usr/bin/env python3
"""Extract authenticated private Classic Reverb profile/control resources."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256

def recover(memory):
 e=memory['EXTERNAL'];p={**e,**memory['P']}
 anchors={0x50d3b:0x0af0a9,0x50d3c:0x50f14,0x50f14:0x60f400,0x50f50:0x050954,0x51004:0x0a71ce,0x51032:0x062c80,0x5105a:0x062080,0x510c2:0x75d800,0x51123:0x02aa96,0x563a9:0x563af,0x563b6:0x0bf080,0x563b7:0x50c8f,0x50c8f:0x0409b1,0x50c90:0x040cb4,0x56576:0x563a9,0x5658c:0x54e05,0x5658d:0x566b1,0x5658f:0x5c3d8,0x56592:0x5c344,0x56595:0x5c26d,0x565b7:0x0a728e,0x565b8:0x566b1}
 require(all(p.get(a)==v for a,v in anchors.items()),'Unrecognized Classic Reverb body')
 require(e.get(0x47b52+2*511)==0x565a8,'Unknown raw511 late-delay producer')
 for raw,callback in ((257,0x50dfb),(258,0x50de3),(259,0x50e93),(260,0x50ea7),(261,0x50eaf),(262,0x50ebe),(263,0x50e6a),(264,0x50e3d),(265,0x50e9f)):
  require(e.get(0x47b52+2*raw)==callback,'Unknown Reverb receiver')
 geometry=[];curves=[]
 for i in range(4):
  at=e[0x46dd5+2*i];curve=e[0x46dd6+2*i]
  require(at==0x46e01+43*i and curve==0x46ddd+9*i,'Unexpected profile pointers')
  geometry.extend(e[at+j] for j in range(44));curves.extend(e[curve+j] for j in range(9))
 words=geometry+curves+[e[a] for a in range(0x48471,0x48492)]+[e[a] for a in range(0x46d96,0x46da0)]+[e[0x4696c]]+[e[a] for a in range(0x48575,0x4858b)]
 require(len(words)==278,'Unexpected resources')
 return struct.pack('<8I',0x56525656,1,0x50f14,4,44,9,33,278)+b''.join(v.to_bytes(3,'little') for v in words)

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
 require(not a.output.exists(),'Use a fresh private output directory');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
 _,_,m,origin=extract(a.firmware.read_bytes());payload=recover(m);a.output.mkdir(parents=True);(a.output/'reverb.bin').write_bytes(payload)
 write_json(a.output/'provenance.json',dict(**origin,extractor_sha256=sha256(Path(__file__)),resource_sha256=sha256(a.output/'reverb.bin'),scope='Original negative-X64 Reverb component resources'))
if __name__=='__main__':main()
