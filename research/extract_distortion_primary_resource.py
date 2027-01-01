#!/usr/bin/env python3
"""Bundle the private complete immutable Soft/Medium distortion neighborhoods."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_distortion_classic_word import recover,control_resource

def resource(memory):
    primary,recipe=recover(memory);controls=control_resource(memory)
    # The original format retains unavailable outer neighbors for1/4. Only
    # the two complete central neighborhoods are admitted by this adapter.
    mask=primary[32+3*(4*1026+9+4*9):]
    require(all(v==1 for row in (1,2) for v in mask[row*1026:(row+1)*1026]),
            'Soft/Medium require complete immutable curve neighborhoods')
    words=[memory['X'][at] for at in (0x1f04,0x1fa7)]
    size=32+len(controls)+len(primary)+6
    return struct.pack('<8I',0x50534456,1,size,48000,2,3,64,0x56b80)+controls+primary+b''.join(v.to_bytes(3,'little') for v in words),dict(
        scope='Soft2/Medium3 static complete neighborhoods only; Light1/Hard4 outer words remain unavailable',
        primary_recipe=recipe,globals_sources=[0x1f04,0x1fa7],selector_receiver=0x50751,drive_receiver=0x50766)

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    require(not a.output.exists(),'Use fresh private output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware')
    _,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=resource(memory);a.output.mkdir(parents=True)
    target=a.output/'ti2-distortion-primary.bin';target.write_bytes(payload)
    write_json(a.output/'receipt.json',dict(**origin,recipe=recipe,resource_sha256=sha256(target),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
