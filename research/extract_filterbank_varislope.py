#!/usr/bin/env python3
"""Authenticate private VariSlope 9–11 resources and original node topology."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import resource as denominator_resource,FIRMWARE_SHA256

NODES={0x5b8a5:2,0x5b93e:3,0x5b812:4,0x5b96f:3,0x5ba46:3,0x5ab49:4,
       0x5aba4:4,0x5abd4:4,0x5ac3c:7,0x5ab6c:5,0x5b9bb:4,0x595b7:4,
       0x5966e:3,0x5969b:2,0x54e23:2,0x54e84:2,0x454dbe:1}
WRAPPERS=(0x57a85,0x57b32,0x57bdf)

def recover(memory):
 e=memory['EXTERNAL'];x=memory['X'];y=memory['Y']
 require(e[0x576df]==11 and tuple(e[0x576e0+s] for s in range(9,12))==WRAPPERS,'Unknown VariSlope selector map')
 require([e[0x56544+i] for i in range(4)]==[0x1e80,0x1ec0,0x1e80,0x1ec0],'Unexpected MAIN in-place Filter Bank arguments')
 require(y[0x16]==1,'Unknown original Y16 bootstrap')
 for descriptor,runtime in ((0x5ab6c,0x5ab72),(0x5ac3c,0x5ac42),(0x54e23,0x54e29),(0x54e84,0x54e8a),(0x5969b,0x596a1)):
  require(e[descriptor]==runtime,'Unexpected node entry')
 profiles=[]
 for selector,wrapper in zip(range(9,12),WRAPPERS):
  require([e[wrapper+i] for i in (0,1,2,4,5)]==[0x61f400,4,0x62f400,0xaf080,0x57da5],'Unknown wrapper')
  body=e[wrapper+3];require([e[body+i] for i in range(4)]==[0x980000|body,0x980000|(body+1),0xa80000|(body+2),0xa80000|(body+3)],'Unknown alias ports')
  cursor=body+4;nodes=[]
  while e[cursor]!=0x457dc4:
   d=e[cursor];require(d in NODES,'Unknown VariSlope node at '+hex(cursor));n=NODES[d]
   nodes.append(dict(address=cursor,descriptor=d,args=[e[cursor+1+i] for i in range(n)]));cursor+=n+1
   require(cursor-body<512,'Unterminated VariSlope program')
  require(sum(n['descriptor']==0x5969b for n in nodes)==6,'Wrong stereo section count')
  require(sum(n['descriptor']==0x54e23 for n in nodes)==2 and sum(n['descriptor']==0x54e84 for n in nodes)==2,'Wrong conditional section gates')
  profiles.append(dict(selector=selector,wrapper=wrapper,body=body,nodes=nodes))
 for at,count in ((0x5d891,16),(0x5d8a3,16),(0x5d8b5,2),(0x5d8b9,2)):require(e[at]==count,'Unexpected control table length')
 words=[x[0x1e71],x[0x1f03],x[0x1f04],e[0x5785f],x[0x1f0b],x[0x1f16],e[0x5d773],e[0x5d772]]
 for at,size in ((0x5d892,17),(0x5d8a4,17),(0x5d8b6,3),(0x5d8ba,3),(0x5d8bd,17),(0x5a73f,65),(0x5abfa,50)):
  words.extend(e[at+i] for i in range(size))
 require(len(words)==180,'Wrong control resource size')
 payload=struct.pack('<8I',0x504c5356,1,3665,17,65,50,26,129)+b''.join(w.to_bytes(3,'little') for w in words)+denominator_resource(memory)[32:]
 require(len(payload)==32+3665*3,'Wrong VariSlope resource size')
 return profiles,payload

def plan(profile):
 bindings={profile['body']:0x74000,profile['body']+1:0x75000,profile['body']+2:0x74000,profile['body']+3:0x75000}
 def resolve(p):
  if p<0x800000:return p
  identity=p&0x7ffff
  if identity not in bindings:bindings[identity]=0x73000+len(bindings)
  return bindings[identity]
 return ''.join(f'{n["address"]:x} {n["descriptor"]:x} {len(n["args"]):x} '+
                ' '.join(f'{resolve(p):x}' for p in n['args'])+'\n' for n in profile['nodes'])

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',required=True,type=Path);a=p.parse_args()
 require(not a.output.exists(),'Use a fresh private output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware')
 _,_,memory,origin=extract(a.firmware.read_bytes());profiles,payload=recover(memory);a.output.mkdir(parents=True)
 (a.output/'varislope.bin').write_bytes(payload)
 for profile in profiles:(a.output/f'selector{profile["selector"]}.plan').write_text(plan(profile))
 write_json(a.output/'receipt.json',dict(**origin,profiles=profiles,resource_sha256=sha256(a.output/'varislope.bin'),source_sha256=sha256(Path(__file__)),scope='Original topology and immutable private tables, no sampled coefficient rows'))
if __name__=='__main__':main()
