#!/usr/bin/env python3
"""Recover authenticated Formant source profiles; private payload only."""
import struct
from dsp_lab.firmware import WordFormat,encode_words
from extract_effect_presets import require
def recover(memory):
 p={**memory['EXTERNAL'],**memory['P']}
 anchors={0x567d0:0x568a2,0x567d1:0x56973,0x568bb:0x5b96f,0x568bf:0x5b93e,0x568c3:0x5b93e,0x568c7:0x592cc,0x56990:0x5b96f,0x56994:0x5b93e,0x56998:0x5b93e,0x569a8:0x592cc,0x569ae:0x592cc}
 require(all(p.get(a)==v for a,v in anchors.items()),'Unknown Formant source graph')
 return struct.pack('<4I',0x46525343,1,2,2)+encode_words([p[0x568ea],p[0x568eb]],WordFormat(3,24,'little')),dict(models=[6,7],templates=[0x568a2,0x56973],profile_words=2,base_pitch_actual_X1E70_required=True,compiler_fill_and_cache_not_inferred=True)

def main():
 import argparse
 from pathlib import Path
 from dsp_lab.provenance import sha256,write_json
 from extract_effect_presets import extract
 from extract_biquad_denominator import FIRMWARE_SHA256
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
 require(not a.output.exists(),'Use fresh output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware');_,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=recover(memory);a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(payload);write_json(a.output.with_suffix(a.output.suffix+'.json'),dict(**origin,**recipe,source_sha256=sha256(Path(__file__)),resource_sha256=sha256(a.output)))
if __name__=='__main__':main()
