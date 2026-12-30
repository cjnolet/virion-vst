#!/usr/bin/env python3
"""Extract authenticated private Grain4/5 control tables; never publish payloads."""
import struct
from dsp_lab.firmware import WordFormat,encode_words
from extract_effect_presets import require

def recover(memory):
 p={**memory['EXTERNAL'],**memory['P']};e=memory['EXTERNAL']
 anchors={0x12d:0x21c400,0x567ce:0x5685f,0x567cf:0x568ed,0x56871:0x5922e,0x5688b:0x5afbe,0x56898:0x5aefa,0x5689b:0x591e6,0x56935:0x58fea,0x56943:0x59052,0x56954:0x59052,0x5696c:0x591e6}
 require(all(p.get(at)==v for at,v in anchors.items()),'Unknown Grain4/5 source graph')
 words=[*[e[0x59280+i] for i in range(13)],*[e[0x58e68+i] for i in range(129)],*[e[0x5bc42+i] for i in range(33)]]
 payload=struct.pack('<4I',0x47525343,1,175,2)+encode_words(words,WordFormat(3,24,'little'))
 return payload,dict(models=[4,5],templates=[0x5685f,0x568ed],table_words=175,original_constructor_fields_required=True,actual_fill_argument_required=True,cache_allocation_compiler_not_inferred=True)

def main():
 import argparse
 from pathlib import Path
 from dsp_lab.provenance import sha256,write_json
 from extract_effect_presets import extract
 from extract_biquad_denominator import FIRMWARE_SHA256
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
 require(not a.output.exists(),'Use fresh output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware');_,_,m,origin=extract(a.firmware.read_bytes());payload,recipe=recover(m);a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(payload);write_json(a.output.with_suffix(a.output.suffix+'.json'),dict(**origin,**recipe,source_sha256=sha256(Path(__file__)),resource_sha256=sha256(a.output)))
if __name__=='__main__':main()
