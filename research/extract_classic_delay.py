#!/usr/bin/env python3
"""Authenticated Classic Delay0 control resources and positive-mode recipe."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_lfo_word_resources import recover as lfo_resource

def recover(memory):
 e=memory['EXTERNAL'];p={**e,**memory['P']}
 anchors={0x57323:3,0x57324:0x57340,0x57325:0x573a9,0x57326:0x574a6,0x57327:0x575bf,0x57329:0xc,0x5732a:0x57330,0x5732b:0x57329,0x57337:0x0bf080,0x57338:0x50c93,0x50c93:0x0a71ce,0x50d45:0x0d0312,0x50d9f:0x0140c0,0x50da0:0x800000,0x50da3:0x0c1c10,0x50dc3:0x063f80,0x50dd4:0x4ed200,0x50e47:0x0b74ce,0x50e5a:0x0c1d2e,0x50f14:0x60f400}
 require(all(p.get(a)==w for a,w in anchors.items()),'Unexpected Classic Delay0 implementation')
 for ordinal,callback in ((112,0x50e06),(113,0x50ddf),(114,0x50e66),(115,0x50ea2),(116,0x50ea9),(117,0x50e9a),(118,0x50eb2),(119,0x50ec9),(266,0x5734c)):
  require(e[0x47b52+2*ordinal]==callback,'Unexpected Delay receiver')
 words=[e[a] for a in range(0x46d05,0x46d26)]+[e[a] for a in range(0x46cc1,0x46d01)]+[e[a] for a in range(0x46d96,0x46dca)]
 require(len(words)==149,'Control layout mismatch')
 payload=struct.pack('<8I',0x594c4456,1,0x50c93,33,64,26,2,149)+b''.join(v.to_bytes(3,'little') for v in words)
 return payload,dict(schema='virion-classic-delay-v1',selector=0,entry=0x50c93,part_owned=True,ring_words=32766,ring_modulus=32765,frames=64,allocated_memory_required=True,negative_mode='separate Reverb50F14 not admitted',tape_selectors='1/2/3 separate graphs not admitted',receivers=[112,113,114,115,116,117,118,119],shared_lfo_entry=0x312)
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args();require(not a.output.exists(),'Use a fresh private directory');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
 _,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=recover(memory);a.output.mkdir(parents=True);(a.output/'controls.bin').write_bytes(payload);(a.output/'lfo.txt').write_text(lfo_resource(memory));write_json(a.output/'recipe.json',recipe);write_json(a.output/'provenance.json',dict(**origin,extractor_sha256=sha256(Path(__file__)),resources_sha256={n:sha256(a.output/n) for n in ('controls.bin','lfo.txt')}))
if __name__=='__main__':main()
