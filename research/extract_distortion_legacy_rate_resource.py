#!/usr/bin/env python3
"""Bundle private TI2 old reducer/filter tables and qualified live48kHz globals."""
import argparse,json,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_distortion_rate_word import recover

def resource(memory,context):
    require(context['firmware_sha256']==FIRMWARE_SHA256 and context['status']=='complete' and
            context['default_and_observed_golden_pcm_exact'] and context['scratch_removed'],
            'Require completed golden-qualified PCM-neutral context')
    for key in ('golden_diagnostics','observer_diagnostics'):
        require(context[key]['mmu_mappings']==2 and context[key]['emulator_faults']==0,'Unqualified original context')
    values={}
    for line in context['calibration_globals']:
        core,space,address,value=line.split();values[int(core),space,int(address,16)]=int(value,16)
    require(all(values[core,'Y',0x43]==0x18b4ec for core in (0,1)),'Require actual48kHz control context')
    words=[values[0,'X',at] for at in (0x1f04,0x484b5,0x484b7)]
    require(all(values[1,'X',at]==word for at,word in zip((0x1f04,0x484b5,0x484b7),words)),
            'Both DSPs must agree on legacy rate globals')
    e=memory['EXTERNAL']
    require([e[0x46d2c+i] for i in range(12)]==[0,0x1453e4,0x1453e8,0x1453ec,0x1453f0,
        0x3453f4,0x7453f8,0x453fc,0x345400,0x45404,0x4540c,0x45414],'Unknown legacy selector records')
    payload,recipe=recover(memory);size=32+len(payload)+9
    return struct.pack('<8I',0x4c524456,1,size,48000,8,11,64,0x56bd5)+payload+b''.join(w.to_bytes(3,'little') for w in words),dict(
        scope='Static old reducer/filter tables with golden-qualified two-DSP live48kHz globals; no complete supervisor/pool claim',
        rate_recipe=recipe,globals_sources=[0x1f04,0x484b5,0x484b7],global_words=words,
        selector_receiver=0x50751,drive_receiver=0x50766,part_gain_producer=0x504b8)

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path)
    p.add_argument('--context',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    require(not a.output.exists(),'Use fresh private output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware')
    _,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=resource(memory,json.loads(a.context.read_text()))
    a.output.mkdir(parents=True);target=a.output/'ti2-distortion-legacy-rate.bin';target.write_bytes(payload)
    write_json(a.output/'receipt.json',dict(**origin,recipe=recipe,context_sha256=sha256(a.context),resource_sha256=sha256(target),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
