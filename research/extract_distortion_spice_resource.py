#!/usr/bin/env python3
"""Extract private static tables/globals for native TI2 spice distortion."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_distortion_classic_word import control_resource
from extract_distortion_spice_word import recover

def resource(memory):
    e=memory['EXTERNAL'];x=memory['X'];y=memory['Y']
    require([e[0x56533+i] for i in range(3)]==[0x5b8a5,0x56521,0x1fa8] and e[0x5b8a5]==0x5b8ab,
            'Unknown modern MAIN copy descriptor/body')
    controls=control_resource(memory);spice,recipe=recover(memory)
    require(recipe['unknown']==0,'Native spice adapter requires every static neighborhood word')
    words=[x[0x1f04],e[0x56521],y[0x17],y[0x16],x[0x1fa7]]
    require(all(0<=word<=0x7fffff for word in words) and words[3]==1,'Invalid modern MAIN globals')
    size=32+len(controls)+len(spice)+15
    return struct.pack('<8I',0x53534456,1,size,48000,20,25,64,0x5654e)+controls+spice+b''.join(word.to_bytes(3,'little') for word in words),dict(
        scope='Standard modern MAIN5654E,48kHz native spice20..25 adapter; fully populated loader neighborhood',
        offset_source=0x56521,offset_copy_node=0x56533,offset_copy_descriptor=0x5b8a5,offset_copy_entry=0x5b8ab,
        globals_sources=[0x1f04,0x56521,0x17,0x16,0x1fa7],spice_recipe=recipe)

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('firmware',type=Path)
    parser.add_argument('--output',type=Path,required=True);args=parser.parse_args()
    require(not args.output.exists(),'Use a fresh private output directory')
    require(sha256(args.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
    _,_,memory,origin=extract(args.firmware.read_bytes());payload,recipe=resource(memory)
    args.output.mkdir(parents=True);target=args.output/'ti2-distortion-spice.bin';target.write_bytes(payload)
    write_json(args.output/'receipt.json',dict(**origin,recipe=recipe,resource_sha256=sha256(target),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
