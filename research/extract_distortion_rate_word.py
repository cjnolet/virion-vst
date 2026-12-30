#!/usr/bin/env python3
"""Authenticate TI2 56BD5 reducer/filter resources; private firmware required."""
import struct
from extract_effect_presets import require
from extract_main_graph_plan import recover as graph_rows

def recover(memory):
 e=memory['EXTERNAL'];p={**e,**memory['P']};rows=graph_rows(memory)
 selectors=(8,9,10,11,18,19)
 for s in selectors:require(rows[2]['choices'][s]['body']==0x56bd5,'Unexpected rate graph')
 for a,v in {0x56c57:0x053fa6,0x56c58:0x3e0200,0x50305:0x029cbe,0x50339:0x270000,0x5036d:0x270000,0x5037f:0x270000,0x5c128:0x60db00,0x5c17b:0x60db00}.items():require(p[a]==v,'Unknown reducer implementation')
 words=[e[0x46ca1+i] for i in range(9)]+[e[0x46caa+i] for i in range(23)]+[e[0x46cc1+i] for i in range(64)]+[e[0x590a0+i] for i in range(34)]
 recipe=dict(selectors=selectors,body=0x56bd5,old_bit_table=0x46ca1,old_rate_table=0x46caa,first_order_table=0x46cc1,rate_table=0x590a0,resource_scope='Authenticated populated loader coefficient tables only; mutable control context supplied explicitly')
 words += [e[0x5c10d+i] for i in range(10)]
 return struct.pack('<8I',0x52534456,1,9,23,64,34,0x56bd5,len(words))+b''.join(v.to_bytes(3,'little') for v in words),recipe

def main():
 import argparse
 from pathlib import Path
 from dsp_lab.provenance import sha256,write_json
 from extract_effect_presets import extract
 from extract_distortion_classic_word import control_resource
 from extract_biquad_denominator import FIRMWARE_SHA256
 parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('firmware',type=Path);parser.add_argument('--output',type=Path,required=True);args=parser.parse_args()
 require(not args.output.exists(),'Use fresh private output');require(sha256(args.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
 _,_,memory,origin=extract(args.firmware.read_bytes());payload,recipe=recover(memory);args.output.mkdir(parents=True);(args.output/'rate.bin').write_bytes(payload);(args.output/'controls.bin').write_bytes(control_resource(memory));write_json(args.output/'recipe.json',recipe);write_json(args.output/'receipt.json',dict(**origin,extractor_sha256=sha256(Path(__file__)),resource_sha256=sha256(args.output/'rate.bin'),controls_sha256=sha256(args.output/'controls.bin')))
if __name__=='__main__':main()
