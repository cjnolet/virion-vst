#!/usr/bin/env python3
"""Recover authenticated private Stereo Widener7 graph and lookup resources."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import resource as denominator_resource,FIRMWARE_SHA256
NODES={0x5af35:('sum',3),0x5b926:('negative_amount',3),0x5b9bb:('tune',4),0x5b93e:('add',3),0x595b7:('coefficients',4),0x5969b:('audio',2),0x59769:('audio_add',2),0x5afec:('wet_add',4)}
def recover(memory):
 e=memory['EXTERNAL'];x=memory['X']
 require(e[0x57c7c]==0x5df34,'Unexpected Widener selector')
 require([e[0x5df34+i] for i in range(6)]==[0x61f400,4,0x62f400,0x5df3a,0x0af080,0x57da5],'Unexpected Widener registration')
 require([e[0x5df3a+i] for i in range(4)]==[0x9ddf3a,0x9ddf3b,0xaddf3c,0xaddf3d],'Unexpected Widener ports')
 nodes=[];cursor=0x5df3e
 while e[cursor]!=0x457dc4:
  descriptor=e[cursor];require(descriptor in NODES,'Unknown Widener node '+hex(cursor));kind,count=NODES[descriptor];args=[e[cursor+1+i] for i in range(count)]
  nodes.append(dict(site=cursor,descriptor=descriptor,kind=kind,args=args));cursor+=count+1
  require(cursor<=0x5df81,'Unterminated Widener graph')
 require(cursor==0x5df81 and [n['kind'] for n in nodes]==['sum','negative_amount','tune','add','add','add','coefficients','audio','coefficients','audio_add','coefficients','audio_add','coefficients','audio_add','wet_add','wet_add'],'Unexpected Widener topology')
 expected=[
  [0x9ddf3a,0x9ddf3b,0xaddf3e],[0x566a7,0xa5df42,0],
  [0x566a8,0x5df32,0x5df31,0xa5df46],
  [0x95df46,0x5df32,0xa5df4b],[0x95df4b,0x5df32,0xa5df4f],[0x95df4f,0x5df32,0xa5df53],
  [0x95df46,0x5df30,0x566a7,0x459606],[0x9ddf3e,0xaddf57],
  [0x95df4b,0x5df30,0x95df42,0x459606],[0x9ddf3e,0x9ddf57],
  [0x95df4f,0x5df30,0x566a7,0x459606],[0x9ddf3e,0x9ddf57],
  [0x95df53,0x5df30,0x95df42,0x459606],[0x9ddf3e,0x9ddf57],
  [0x1f04,0x9ddf57,0x9ddf3a,0xaddf3c],[0x1f09,0x9ddf57,0x9ddf3b,0xaddf3d]]
 require([n['args'] for n in nodes]==expected,'Unexpected Widener control/audio topology')
 words=[e[a] for a in (0x5df30,0x5df31,0x5df32)]+[x[a] for a in (0x1f04,0x1f09)]
 payload=struct.pack('<8I',0x44575456,1,7,4,5,225,226,0)+denominator_resource(memory)+b''.join(w.to_bytes(3,'little') for w in words)
 return payload,dict(selector=7,wrapper=0x5df34,body=0x5df3a,nodes=nodes)
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args();require(not a.output.exists(),'Use fresh private output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
 _,_,m,provenance=extract(a.firmware.read_bytes());payload,recipe=recover(m);a.output.mkdir(parents=True);(a.output/'widener.bin').write_bytes(payload);write_json(a.output/'recipe.json',recipe);write_json(a.output/'receipt.json',dict(**provenance,resource_sha256=sha256(a.output/'widener.bin'),scope='Original word graph resources; no full preset parity'))
if __name__=='__main__':main()
