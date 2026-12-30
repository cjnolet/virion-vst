#!/usr/bin/env python3
"""Extract authenticated private Wavetable source-control data, without code."""
import struct
from pathlib import Path
from dsp_lab.firmware import WordFormat,encode_words
from extract_effect_presets import require

def recover(memory):
    external=memory['EXTERNAL'];program={**external,**memory['P']}
    anchors={0x58f42:0x240100,0x58f5c:0x57db00,0x590d3:0x60db00,
             0x59121:0x60db00,0x59234:0x60db00,0x5fc06:0x56e000,
             0x567ea:0x310d00,0x566c6:0x240000,0x567c9:7,0x567cc:0x567ea,
             0x567fc:0x5922e,0x567ff:0x5ba46,0x56803:0x58f56,
             0x5680a:0x590cd,0x5680f:0x5911b}
    require(all(program.get(a)==w for a,w in anchors.items()),'Unknown Wavetable source instruction layout')
    words=[external[0x590a0],*[external[0x5ba8a+i] for i in range(65)]]
    payload=struct.pack('<4I',0x56575343,1,65,1)+encode_words(words,WordFormat(3,24,'little'))
    return payload,dict(model=2,template=0x567ea,pitch=0x59234,phase=0x58f5c,
                        selector=0x590d3,sample=0x59121,exponential_words=65,
                        sharpness_scale_words=1,decoded_waves='Separate user-owned decoded WaveLibrary; no synthesized cache cells')

def main():
    import argparse
    from dsp_lab.provenance import sha256,write_json
    from extract_effect_presets import extract
    from extract_biquad_denominator import FIRMWARE_SHA256
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('firmware',type=Path);parser.add_argument('--output',type=Path,required=True);a=parser.parse_args()
    require(not a.output.exists(),'Use fresh private output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
    _,_,memory,origin=extract(a.firmware.read_bytes());data,recipe=recover(memory)
    a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(data)
    write_json(a.output.with_suffix(a.output.suffix+'.json'),dict(**origin,**recipe,extractor_sha256=sha256(Path(__file__)),resource_sha256=sha256(a.output)))
if __name__=='__main__':main()
