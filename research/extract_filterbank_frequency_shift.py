#!/usr/bin/env python3
"""Extract authenticated private Filter Bank Frequency Shifter2 resources."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_filterbank_ring import recover as ring_resource
from extract_main_highpass import resource as hp_resource
NODES={0x54e05:('guard',2),0x5bb62:('mix',4),0x5922e:('rate_factor',2),0x5ba6a:('frequency',3),0x5b988:('multiply',3),0x58ef6:('phase',2),0x5b96f:('offset',3),0x59023:('offset_vector',3),0x591c8:('wave_shape',0),0x5911b:('wave',2),0x594a2:('allpass_coefficients',3),0x5951f:('allpass',2),0x5b07f:('product',4),0x5af35:('sum',3),0x5af59:('dry',3),0x5afec:('wet_add',4)}
def recover(memory):
 e=memory['EXTERNAL'];require(e[0x576e2]==0x57728,'Unexpected Frequency Shifter2 wrapper')
 require([e[0x57728+i] for i in range(6)]==[0x61f400,4,0x62f400,0x5772e,0x0af080,0x57da5],'Unexpected Frequency Shifter2 registration')
 require([e[0x5772e+i] for i in range(4)]==[0x9d772e,0x9d772f,0xad7730,0xad7731],'Unexpected Frequency Shifter2 ports')
 nodes=[];cursor=0x57732
 while cursor<0x57800:
  descriptor=e[cursor];require(descriptor in NODES,'Unknown Frequency Shifter2 node '+hex(cursor));kind,count=NODES[descriptor]
  args=[e[cursor+1+i] for i in range(count)];nodes.append(dict(site=cursor,descriptor=descriptor,kind=kind,args=args));cursor+=count+1
 require(cursor==0x57800 and [e[cursor+i] for i in range(3)]==[0x454dbe,0x57800,0x457dc4],'Unexpected Frequency Shifter2 guard join')
 require(sum(n['kind']=='allpass' for n in nodes)==20 and sum(n['kind']=='allpass_coefficients' for n in nodes)==10,'Unexpected allpass topology')
 r,_=ring_resource(memory);hp=hp_resource(memory)
 payload=struct.pack('<8I',0x53465156,1,2,len(r),len(hp),10,20,0)+r+hp+b''.join(e[0x5dfc4+i].to_bytes(3,'little') for i in range(10))
 return payload,dict(selector=2,wrapper=0x57728,body=0x5772e,nodes=nodes)
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
 require(not a.output.exists(),'Use a fresh output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware');_,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=recover(memory)
 a.output.mkdir(parents=True);(a.output/'frequency-shift.bin').write_bytes(payload);write_json(a.output/'recipe.json',recipe);write_json(a.output/'receipt.json',dict(**origin,resource_sha256=sha256(a.output/'frequency-shift.bin'),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
