#!/usr/bin/env python3
"""Extract authenticated private Character8 Speaker Cabinet graph/resources."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import resource as denominator_resource,FIRMWARE_SHA256
NODES={0x5ba0c:('interpolate',4),0x5bbc6:('split',4),0x595b7:('coefficients',4),0x5969b:('audio',2),0x59769:('audio_add',2),0x5af90:('gain_shift',4)}
def recover(memory):
 e=memory['EXTERNAL'];x=memory['X']
 require(e[0x57c74]==8 and e[0x57c7d]==0x5df86,'Unexpected Character8 dispatch')
 require([e[0x5df86+i] for i in range(6)]==[0x61f400,4,0x62f400,0x5df8c,0x0af080,0x57da5],'Unexpected Cabinet registration')
 require([e[0x5df8c+i] for i in range(4)]==[0x9ddf8c,0x9ddf8d,0xaddf8e,0xaddf8f],'Unexpected Cabinet ports')
 nodes=[];at=0x5df90
 while at<0x5dfbf:
  descriptor=e[at];require(descriptor in NODES,'Unknown Cabinet node '+hex(at));kind,n=NODES[descriptor]
  nodes.append(dict(site=at,descriptor=descriptor,kind=kind,args=[e[at+1+i] for i in range(n)]));at+=n+1
 require(at==0x5dfbf and e[at]==0x457dc4,'Unexpected Cabinet termination')
 require([n['kind'] for n in nodes]==['interpolate','split','interpolate','coefficients','audio','audio','coefficients','audio_add','audio_add','gain_shift','gain_shift'],'Unexpected Cabinet topology')
 words=[x[at] for at in (0x1f06,0x1f07,0x1f04,0x1f10)]+[e[at] for at in (0x5df82,0x5df83,0x5df84)]
 return struct.pack('<8I',0x42434356,1,8,7,0x5df8c,0x59606,0x5976f,2)+denominator_resource(memory)+b''.join(w.to_bytes(3,'little') for w in words),dict(selector=8,name='Speaker Cabinet',nodes=nodes)
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args();require(not a.output.exists(),'Use a fresh private output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
 _,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=recover(memory);a.output.mkdir(parents=True);(a.output/'cabinet.bin').write_bytes(payload);write_json(a.output/'recipe.json',recipe);write_json(a.output/'receipt.json',dict(**origin,resource_sha256=sha256(a.output/'cabinet.bin'),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
