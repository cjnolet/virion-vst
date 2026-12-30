#!/usr/bin/env python3
"""Extract authenticated private Vowel selector3 lookup resources and graph."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import resource as denominator_resource,FIRMWARE_SHA256
NODES={0x5ba46:('shape',3),0x5b812:('spread',4),0x5b93e:('add',3),0x5b96f:('subtract',3),
       0x5ab49:('slope',4),0x5abd4:('weight',4),0x595b7:('denominator',4),
       0x5969b:('audio',2),0x59769:('audio_add',2),0x5bb62:('mix',4),
       0x5af59:('dry',3),0x5afec:('wet_add',4)}
def recover(memory):
 e=memory['EXTERNAL'];x=memory['X']
 require(e[0x576e3]==0x57861,'Unexpected Vowel wrapper')
 require([e[0x57861+i] for i in range(6)]==[0x61f400,4,0x62f400,0x57867,0x0af080,0x57da5],'Unexpected Vowel registration')
 require([e[0x57867+i] for i in range(4)]==[0x9d7867,0x9d7868,0xad7869,0xad786a],'Unexpected Vowel ports')
 require(e[0x4f0dd]==12 and e[0x4f0eb]==12,'Unexpected Vowel formant lengths')
 nodes=[];cursor=0x5786b
 while e[cursor]!=0x457dc4:
  descriptor=e[cursor];require(descriptor in NODES,'Unknown Vowel node '+hex(cursor))
  kind,count=NODES[descriptor];args=[e[cursor+1+i] for i in range(count)]
  require(0x5669c not in args and 0x5669d not in args,'Unexpected Vowel shape control')
  nodes.append(dict(site=cursor,descriptor=descriptor,kind=kind,args=args));cursor+=count+1
  require(cursor<0x578ca,'Unterminated Vowel graph')
 require(cursor==0x578c9 and [n['kind'] for n in nodes].count('audio')==2 and [n['kind'] for n in nodes].count('audio_add')==2,'Unexpected Vowel audio graph')
 words=[e[base+1+i] for base in (0x4f0dd,0x4f0eb) for i in range(13)]
 words += [e[0x5a73f+i] for i in range(65)]
 words += [e[0x5bb36+i] for i in range(34)]
 words += [e[0x5785f],x[0x1f03],e[0x5ab3b],e[0x5785d],e[0x5785e],x[0x1f0d],x[0x1f04]]
 require(len(words)==132,'Unexpected Vowel resource size')
 payload=struct.pack('<8I',0x4c565456,1,3,2,13,65,34,132)+denominator_resource(memory)+b''.join(w.to_bytes(3,'little') for w in words)
 return payload,dict(selector=3,wrapper=0x57861,body=0x57867,nodes=nodes)
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
 require(not a.output.exists(),'Use a fresh private output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
 _,_,memory,provenance=extract(a.firmware.read_bytes());payload,recipe=recover(memory);a.output.mkdir(parents=True)
 (a.output/'vowel.bin').write_bytes(payload);write_json(a.output/'recipe.json',recipe)
 write_json(a.output/'receipt.json',dict(**provenance,resource_sha256=sha256(a.output/'vowel.bin'),resource_bytes=len(payload),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
