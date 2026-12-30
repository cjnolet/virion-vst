#!/usr/bin/env python3
"""Extract authenticated private Ring Modulator1 graph and lookup resources."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
NODES={0x54e05:('guard',2),0x5ba27:('mix_shape',3),0x5ba0c:('mix_gain',4),0x5bb62:('mix',4),
       0x5922e:('rate_factor',2),0x5ba6a:('frequency',3),0x5b988:('multiply',3),
       0x58ef6:('phase',2),0x5b96f:('offset',3),0x59023:('offset_vector',3),
       0x591c8:('wave_shape',0),0x5911b:('wave',2),0x5b07f:('ring',4),0x5af90:('dry',4),0x5afec:('wet_add',4)}
def recover(memory):
 e=memory['EXTERNAL'];x=memory['X'];y=memory['Y']
 require(e[0x576e1]==0x57804,'Unexpected Ring1 wrapper')
 require([e[0x57804+i] for i in range(6)]==[0x61f400,4,0x62f400,0x5780a,0x0af080,0x57da5],'Unexpected Ring1 registration')
 require([e[0x5780a+i] for i in range(4)]==[0x9d780a,0x9d780b,0xad780c,0xad780d],'Unexpected Ring1 ports')
 require(e[0x5bc85]==32,'Unexpected Ring1 frequency curve')
 nodes=[];cursor=0x5780e
 while cursor<0x5785a:
  d=e[cursor];require(d in NODES,'Unknown Ring1 node '+hex(cursor));kind,count=NODES[d]
  args=[e[cursor+1+i] for i in range(count)];nodes.append(dict(site=cursor,descriptor=d,kind=kind,args=args));cursor+=count+1
 require(cursor==0x5785a and [e[cursor+i] for i in range(3)]==[0x454dbe,0x5785a,0x457dc4],'Unexpected Ring1 guard join')
 require(len(nodes)==19,'Unexpected Ring1 node count')
 words=[e[0x5bc86+i] for i in range(33)]+[e[0x5ba8a+i] for i in range(65)]+[e[0x5bb36+i] for i in range(34)]+[e[0x5f786+i] for i in range(1025)]
 words += [e[0x5dfce],x[0x1f03],x[0x1f05],x[0x1f0d],e[0x58eea],y[0x17],e[0x4f059],e[0x4f05d]]
 require(len(words)==1165,'Unexpected Ring1 resource size')
 return struct.pack('<8I',0x474e5256,1,1,33,65,34,1025,8)+b''.join(w.to_bytes(3,'little') for w in words),dict(selector=1,wrapper=0x57804,body=0x5780a,nodes=nodes)
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
 require(not a.output.exists(),'Use a fresh output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
 _,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=recover(memory);a.output.mkdir(parents=True)
 (a.output/'ring.bin').write_bytes(payload);write_json(a.output/'recipe.json',recipe);write_json(a.output/'receipt.json',dict(**origin,resource_sha256=sha256(a.output/'ring.bin'),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
