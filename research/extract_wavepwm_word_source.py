#!/usr/bin/env python3
"""Extract authenticated WavePWM spread controls from user-owned TI2 firmware."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from dsp_lab.firmware import WordFormat,encode_words
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256

def recover(memory):
 program={**memory['EXTERNAL'],**memory['P']};e=memory['EXTERNAL']
 anchors={0x567cd:0x56814,0x56814:0x310d00,0x56826:0x5ba46,0x5682a:0x5b9bb,0x5682f:0x5922e,0x56832:0x5ba46,0x56836:0x58f56,0x5683d:0x59052,0x56841:0x5908e,0x56845:0x59023,0x56849:0x590cd,0x5684e:0x5911b,0x56851:0x5911b,0x56854:0x5afec,0x56859:0x5af59,0x59058:0x60db00,0x59029:0x64db00,0x5aff2:0x64db00,0x5af5f:0x61db00}
 require(all(program.get(at)==v for at,v in anchors.items()),'WavePWM literal graph anchor mismatch')
 require(e[0x5bc41]==32,'WavePWM spread geometry mismatch')
 words=[e[0x5bc42+i]for i in range(33)]
 return struct.pack('<4I',0x50575343,1,33,3)+encode_words(words,WordFormat(3,24,'little'))
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
 require(not a.output.exists(),'fresh output required');require(sha256(a.firmware)==FIRMWARE_SHA256,'firmware mismatch');_,_,memory,origin=extract(a.firmware.read_bytes());payload=recover(memory);a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(payload);write_json(a.output.with_suffix(a.output.suffix+'.json'),dict(**origin,resource_sha256=sha256(a.output),spread_words=33,scope='Private WavePWM model3 spread curve; decoded waves and Wavetable control resources remain separate'))
if __name__=='__main__':main()
