#!/usr/bin/env python3
"""Extract private authenticated HyperSaw word-source resources."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
def resource(memory):
 p={**memory['EXTERNAL'],**memory['P']};e=memory['EXTERNAL'];x=memory['X']
 for at,value in {0x567c9:7,0x567cb:0x569f9,0x569f9:0x310d00,0x593ab:0x60db00,0x58015:0x57db00,0x57f73:0x6ef000}.items():require(p.get(at)==value,'HyperSaw graph/processor anchor mismatch')
 rows=[e[at+i]for at,count in ((0x5ba8a,65),(0x59377,28),(0x59372,6),(0x5bc41,34),(0x5bbfd,34),(0x5bb36,34),(0x59280,13),(0x583d4-127,1792))for i in range(count)]+[e.get(0x5ccaa,x.get(0x5ccaa))]
 require(all(v is not None for v in rows),'missing original resource')
 header=[0x53594856,1,0x567c9,1,0x569f9,0x58015,0x57f73,len(rows)]
 return struct.pack('<8I',*header)+b''.join(int(v).to_bytes(3,'little')for v in rows)
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('output',type=Path);a=p.parse_args()
 require(sha256(a.firmware)==FIRMWARE_SHA256,'unexpected firmware');_,_,memory,_=extract(a.firmware.read_bytes());a.output.write_bytes(resource(memory))
if __name__=='__main__':main()
