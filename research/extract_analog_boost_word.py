#!/usr/bin/env python3
"""Recover private original Character0 continuous coefficient resources."""
from extract_main_highpass import resource as hp_resource
from extract_effect_presets import require
import struct
def resource(memory):
 e=memory['EXTERNAL'];require([e[0x57ce3+i] for i in range(10)]==[0x54e05,0x566a7,0x57cf8,0x5ba0c,0x566a8,0x57c7e,0x57c7f,0xa57ce6,0x594a2,0x957ce6],'Unexpected Analog Boost graph')
 return struct.pack('<8I',0x57424156,1,65,0x46d2c,0x57c8d,0x57cdf,225,226)+hp_resource(memory)+b''.join(e[a].to_bytes(3,'little') for a in range(0x46d2c,0x46d6d))+b''.join(e[a].to_bytes(3,'little') for a in (0x57c7e,0x57c7f))

if __name__=='__main__':
 import argparse
 from pathlib import Path
 from dsp_lab.provenance import sha256,write_json
 from extract_effect_presets import extract
 from extract_main_highpass import FIRMWARE_SHA256
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
 require(not a.output.exists(),'Use a fresh private output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
 _,_,memory,provenance=extract(a.firmware.read_bytes());a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(resource(memory))
 write_json(a.output.with_suffix(a.output.suffix+'.json'),dict(**provenance,resource_sha256=sha256(a.output),scope='Original Character0 coefficient resources; no complete preset claim'))
