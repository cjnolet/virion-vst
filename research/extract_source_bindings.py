#!/usr/bin/env python3
"""Authenticate private TI2 model0–7 source port-binding templates."""
import argparse,struct,hashlib
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
WRAPPERS=(0x567d3,0x569f9,0x567ea,0x56814,0x5685f,0x568ed,0x568a2,0x56973)
MASKS=(0x1000,0x1017,0x1f0b,0x1f8f,0x1f4b,0x1feb,0x1f4b,0x1feb)
def recover(memory):
 p={**memory['EXTERNAL'],**memory['P']};require(p[0x567c9]==7,'Unknown source selector table');words=[0x42445356,1,8,13,0x567c9,7,0x57da5,0x57dc4];hashes={}
 for model,wrapper in enumerate(WRAPPERS):
  require(p[0x567ca+model]==wrapper,'Unknown source wrapper');body=wrapper+5;require([p[wrapper+i] for i in range(5)]==[0x310d00,0x62f400,body,0xaf080,0x57da5],'Unknown source binding prologue');ports=[p[body+i] for i in range(13)]
  for i,v in enumerate(ports):require(v==((0xa80000 if i==12 else 0x980000 if i==10 else 0x900000)|((body+i) if MASKS[model]&(1<<i) else 0)),'Changed source port binding')
  words.extend((model,wrapper,body,*ports));hashes[str(model)]=hashlib.sha256(b''.join(v.to_bytes(3,'little') for v in ports)).hexdigest()
 return struct.pack('<'+str(len(words))+'I',*words),dict(source_count=8,argument_count=13,template_sha256=hashes,scope='Actual port binding/finalization source templates; complete descriptor compilation, liveness allocation and decoded-wave bootstrap are separate')
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args();require(not a.output.exists(),'Use fresh private resource path');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware');_,_,memory,origin=extract(a.firmware.read_bytes());resource,metadata=recover(memory);a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(resource);write_json(a.output.with_suffix('.json'),dict(**origin,**metadata,resource_sha256=sha256(a.output),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
