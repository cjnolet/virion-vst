#!/usr/bin/env python3
"""Authenticate original TI2 Character3 empty graph; emit private scalar recipe."""
import argparse
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256

def recover(memory):
 e=memory['EXTERNAL']
 require(e[0x57c74]==8 and e[0x57c78]==0x5e6b0,'Unexpected Character3 dispatch')
 require([e[0x5e6b0+i] for i in range(6)]==[0x61f400,4,0x62f400,0x5e6b6,0x0af080,0x57da5],'Unexpected Vintage3 wrapper')
 require([e[0x5e6b6+i] for i in range(5)]==[0x980000,0x980000,0xa80000,0xa80000,0x457dc4],'Unexpected Vintage3 body')
 return dict(selector=3,wrapper=0x5e6b0,body=0x5e6b6,ports=[0x980000,0x980000,0xa80000,0xa80000],empty=True,nodes=0,coefficient_words=0,history_words=0,consumes_amount=False,consumes_tune=False)

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
 require(not a.output.exists(),'Use a fresh private output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
 _,_,m,origin=extract(a.firmware.read_bytes());write_json(a.output,dict(**origin,recipe=recover(m),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
