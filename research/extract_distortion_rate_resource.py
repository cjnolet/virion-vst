#!/usr/bin/env python3
"""Extract private static tables/globals for the native modern TI2 reducers."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_distortion_classic_word import control_resource
from extract_distortion_rate_word import recover

def resource(memory):
    e=memory['EXTERNAL'];x=memory['X'];y=memory['Y']
    require([e[0x56533+i] for i in range(3)]==[0x5b8a5,0x56521,0x1fa8],
            'Unknown modern MAIN reducer-global producer')
    require(e[0x5b8a5]==0x5b8ab,'Unknown copy descriptor executable entry')
    controls=control_resource(memory);rate,recipe=recover(memory)
    words=[x[0x1f04],e[0x56521],y[0x17],x[0x1fa7],y[0x16],x[0x1e72]]
    require(all(0<=value<=0x7fffff for value in words[:5]) and words[4]==1,
            'Invalid modern MAIN reducer globals')
    size=32+len(controls)+len(rate)+18
    return struct.pack('<8I',0x52444456,1,size,48000,18,19,64,0x5654e)+controls+rate+b''.join(word.to_bytes(3,'little') for word in words),dict(
        scope='Standard modern MAIN5654E,48kHz native reducer adapter, selectors18/19; static coefficient tables only',
        offset_source=0x56521,offset_copy_node=0x56533,offset_copy_descriptor=0x5b8a5,offset_copy_entry=0x5b8ab,offset_target=0x1fa8,
        globals_sources=[0x1f04,0x56521,0x17,0x1fa7,0x16,0x1e72],rate_recipe=recipe)

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('firmware',type=Path)
    parser.add_argument('--output',type=Path,required=True);args=parser.parse_args()
    require(not args.output.exists(),'Use a fresh private output directory')
    require(sha256(args.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
    _,_,memory,origin=extract(args.firmware.read_bytes());payload,recipe=resource(memory)
    args.output.mkdir(parents=True);target=args.output/'ti2-distortion-rate.bin';target.write_bytes(payload)
    write_json(args.output/'receipt.json',dict(**origin,recipe=recipe,resource_sha256=sha256(target),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
