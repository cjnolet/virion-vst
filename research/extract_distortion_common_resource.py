#!/usr/bin/env python3
"""Extract private tables/globals for the native modern MAIN distortion bus."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_distortion_classic_word import control_resource
from extract_distortion_common_word import recover

def resource(memory):
    e=memory['EXTERNAL'];x=memory['X'];y=memory['Y']
    require([e[0x56533+i] for i in range(3)]==[0x5b8a5,0x56521,0x1fa8],
            'Unknown modern MAIN distortion-global producer')
    require(e[0x5b8a5]==0x5b8ab,'Unknown copy descriptor executable entry')
    controls=control_resource(memory);common,recipe=recover(memory)
    words=[x[0x1f04],e[0x56521],y[0x17],x[0x1fa7]]
    require(all(0<=v<=0x7fffff for v in words),'Invalid modern MAIN globals')
    size=32+len(controls)+len(common)+12
    return struct.pack('<8I',0x53434456,1,size,48000,12,17,64,0x5654e)+controls+common+b''.join(w.to_bytes(3,'little') for w in words),dict(
        scope='Standard modern MAIN5654E, 48kHz native adapter, selectors12..17; no mutable wave data',
        offset_source=0x56521,offset_copy_node=0x56533,offset_copy_descriptor=0x5b8a5,offset_copy_entry=0x5b8ab,offset_target=0x1fa8,
        globals_sources=[0x1f04,0x56521,0x17,0x1fa7],common_recipe=recipe)

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path)
    p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    require(not a.output.exists(),'Use a fresh private output directory')
    require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
    _,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=resource(memory)
    a.output.mkdir(parents=True);target=a.output/'ti2-distortion-common.bin';target.write_bytes(payload)
    write_json(a.output/'receipt.json',dict(**origin,recipe=recipe,resource_sha256=sha256(target),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
