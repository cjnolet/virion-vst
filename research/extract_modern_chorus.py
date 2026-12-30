#!/usr/bin/env python3
"""Authenticate private modern Chorus graph/control resources from owned TI2 firmware."""
import argparse,hashlib,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_tape_delay_word import recover as tape_resources
from extract_distortion_classic_word import control_resource

ARITY={
0x54e05:2,0x54e23:2,0x54dbe:1,0x5922e:2,0x594a2:3,0x59503:2,
0x5951f:2,0x59581:2,0x595b7:4,0x5969b:2,0x5971f:2,0x5ae68:3,
0x5af35:3,0x5af59:3,0x5afec:4,0x5b2c4:1,0x5b303:0,0x5b3e1:2,
0x5b489:2,0x5b758:2,0x5b785:3,0x5b7d8:4,0x5b7f5:4,0x5b812:4,
0x5b830:4,0x5b926:3,0x5b93e:3,0x5b988:3,0x5ba0c:4,0x5ba27:3,
0x5ba46:3,0x5bb62:4,0x5c1cd:3,0x5c26d:3,0x5c307:2,0x5c344:2,
0x5c3bb:2,0x5c3d8:2,0x5c548:6,0x5c58a:5,0x5c5ca:6,0x5c612:4,
0x5cfdb:3,0x5d008:3,0x5ee5f:3}
RANGES=((0x5c574,9),(0x5c5b2,10),(0x5bb36,34),(0x5e2e6,13),(0x5e5ad,158),(0x5ebc9,39),(0x5ae65,2),(0x4f000,80))
BODIES=(0x5703b,0x56e74,0x56f63,0x56fcf,0x570c4)
COUNTS=(32,55,26,26,148)

def recover(memory):
 e=memory['EXTERNAL'];p={**e,**memory['P']};y={**e,**memory['Y']}
 require(p[0x56e10]==6,'Unknown Chorus selector table')
 programs=[]
 for selector,body,expected_count in zip(range(2,7),BODIES,COUNTS):
  wrapper=p[0x56e11+selector]&~0x400000
  require([p[wrapper+i] for i in (0,1,2,3,4,5)]==[0x61f400,4,0x62f400,body,0xaf080,0x57da5],'Unknown modern Chorus wrapper')
  require([p[body+i] for i in range(4)]==[(0x980000 if i<2 else 0xa80000)|(body+i) for i in range(4)],'Unknown modern Chorus alias ports')
  cursor=body+4;nodes=[]
  while p[cursor]!=0x457dc4:
   descriptor=p[cursor]&~0x400000
   require(descriptor in ARITY,'Unknown Chorus descriptor '+hex(descriptor));count=ARITY[descriptor]
   if descriptor not in (0x54dbe,0x5ae68):require(p[descriptor]==descriptor+6 and p[descriptor+5]==0x200,'Unknown Chorus kernel '+hex(descriptor))
   args=[p[cursor+1+i] for i in range(count)]
   nodes.append((cursor,descriptor,count,*args,*([0]*(6-count))));cursor+=count+1
   require(cursor-body<700,'Unterminated Chorus program')
  require(len(nodes)==expected_count,'Wrong Chorus node count')
  programs.append(dict(selector=selector,body=body,nodes=nodes,template_sha256=hashlib.sha256(b''.join(p[a].to_bytes(3,'little') for a in range(body,cursor+1))).hexdigest()))
 extra=[y[a+i] for a,n in RANGES for i in range(n)];require(len(extra)==345,'Wrong Chorus table count')
 common,_=tape_resources(memory);payload=struct.pack('<8I',0x48434d56,1,5,2,6,345,9,160)+common+control_resource(memory)+b''.join(v.to_bytes(3,'little') for v in extra)
 for program in programs:
  payload+=struct.pack('<3I',program['selector'],program['body'],len(program['nodes']))
  for row in program['nodes']:payload+=struct.pack('<9I',*row)
 return payload,dict(schema='virion-modern-chorus-v1',selectors=[2,3,4,5,6],node_counts=list(COUNTS),template_sha256={str(p['selector']):p['template_sha256'] for p in programs},scope='Private typed Chorus graph and coefficient resources; native execution/ownership qualification is separate')

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args();require(not a.output.exists(),'Use fresh private output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware')
 _,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=recover(memory);a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(payload);write_json(a.output.with_suffix('.json'),dict(**origin,**recipe,extractor_sha256=sha256(Path(__file__)),resource_sha256=sha256(a.output)))
if __name__=='__main__':main()
