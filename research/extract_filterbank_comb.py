#!/usr/bin/env python3
"""Recover the authenticated private original Filter Bank Comb4 graph."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
NODES={0x5b93e:('add',3),0x5b9f0:('minimum',3),0x5b812:('affine',4),0x5b96f:('subtract',3),0x5925a:('delay',2),0x5b988:('multiply',3),0x5c3bb:('capacity',2),0x5c3d8:('allocate',2),0x5b281:('scheduler_begin',0),0x5b1de:('scheduler_delay',1),0x5b288:('scheduler_select',0),0x5c1cd:('read',3),0x5afec:('wet_add',4),0x5c307:('write',2),0x5b2a2:('scheduler_end',0),0x5ba0c:('mix',4),0x5af59:('dry',3)}
def recover(memory):
 e=memory['EXTERNAL'];x=memory['X'];y=memory['Y']
 require(e[0x576e4]==0x578d0,'Unexpected Comb4 wrapper')
 require([e[0x578d0+i] for i in range(6)]==[0x61f400,4,0x62f400,0x578d6,0x0af080,0x57da5],'Unexpected Comb4 registration')
 require([e[0x578d6+i] for i in range(4)]==[0x9d78d6,0x9d78d7,0xad78d8,0xad78d9],'Unexpected Comb4 ports')
 nodes=[];cursor=0x578da
 while cursor<0x5793b:
  d=e[cursor];require(d in NODES,'Unknown Comb4 node '+hex(cursor));kind,count=NODES[d]
  args=[e[cursor+1+i] for i in range(count)];nodes.append(dict(site=cursor,descriptor=d,kind=kind,args=args));cursor+=count+1
 require(cursor==0x5793b and e[cursor]==0x457dc4,'Unexpected Comb4 graph join')
 require([n['kind'] for n in nodes].count('read')==2 and [n['kind'] for n in nodes].count('write')==2,'Unexpected Comb4 delay topology')
 words=[e[0x5ba8a+i] for i in range(65)]+[e[0x578ca+i] for i in range(5)]+[x[a] for a in (0x1f03,0x1f04,0x1f0d)]+[e[0x4f059],e[0x4f05d]]
 return struct.pack('<8I',0x424d4356,1,4,65,5,3,2,0)+b''.join(w.to_bytes(3,'little') for w in words),dict(selector=4,wrapper=0x578d0,body=0x578d6,nodes=nodes)
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
 require(not a.output.exists(),'Use a fresh output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware');_,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=recover(memory)
 a.output.mkdir(parents=True);(a.output/'comb.bin').write_bytes(payload);write_json(a.output/'recipe.json',recipe);write_json(a.output/'receipt.json',dict(**origin,resource_sha256=sha256(a.output/'comb.bin'),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
