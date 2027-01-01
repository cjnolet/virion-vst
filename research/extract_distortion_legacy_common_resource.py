#!/usr/bin/env python3
"""Bundle private static Digital/Rectifier tables with qualified48kHz globals."""
import argparse,json,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_distortion_classic_word import control_resource,recover as classic_resource
from extract_distortion_common_word import recover as common_resource
from extract_distortion_legacy_rate_resource import resource as qualified_rate_resource

def resource(memory,context):
    _,rate_recipe=qualified_rate_resource(memory,context)
    # Authenticate the primary records/drive producer without certifying their
    # wider curve neighborhoods. Neither curves nor mutable waves are bundled.
    _,primary_recipe=classic_resource(memory)
    common,common_recipe=common_resource(memory);controls=control_resource(memory)
    e=memory['EXTERNAL'];x=memory['X'];words=[e[0x4541c+i] for i in range(9)]+[
        rate_recipe['global_words'][0],x[0x1fa7],rate_recipe['global_words'][2]]
    size=32+len(controls)+len(common)+36
    return struct.pack('<8I',0x4c434456,1,size,48000,5,7,64,0x56b80)+controls+common+b''.join(w.to_bytes(3,'little') for w in words),dict(
        scope='Digital5/Rectifier7 static data and qualified48kHz globals only; no primary curves or mutable Wave Shaper epoch',
        primary_recipe=primary_recipe,common_recipe=common_recipe,rate_recipe=rate_recipe,
        globals_sources=[0x1f04,0x1fa7,0x484b7])

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path)
    p.add_argument('--context',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    require(not a.output.exists(),'Use fresh private output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware')
    _,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=resource(memory,json.loads(a.context.read_text()))
    a.output.mkdir(parents=True);target=a.output/'ti2-distortion-legacy-common.bin';target.write_bytes(payload)
    write_json(a.output/'receipt.json',dict(**origin,recipe=recipe,context_sha256=sha256(a.context),resource_sha256=sha256(target),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
