#!/usr/bin/env python3
"""Authenticate additional common56B80 distortion programs and memory epochs."""
import argparse,json,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_main_graph_plan import recover as graph_rows

def recover(memory,live_context=None,epoch=0,core=0):
 e=memory['EXTERNAL'];rows=graph_rows(memory)
 selectors=[5,6,7,12,13,14,15,16,17]
 require(all(rows[2]['choices'][s]['body']==0x56b80 for s in selectors),'Unexpected common body')
 require([e[0x46d31+i] for i in range(3)]==[0x3453f4,0x7453f8,0x453fc],'Unexpected legacy owner words')
 for at,values in {0x453f4:[1,1,0x502cd,0x45449],0x453f8:[64,0x400c2,0x50297,0x45452],0x453fc:[0,1,0x502e6,1],0x5bca7:[0x5c0d8,1,0x60000],0x5bcb3:[0x5c014,192,0xd7356],0x5bcb6:[0x5c0d8,3,0x98adc],0x5bcb9:[0x5c014,128,0x9e87a],0x5bcbc:[0x5c0d8,2,0x60000],0x5bcbf:[0x5c0d8,1,0]}.items():
  require([e[at+i] for i in range(len(values))]==values,'Unknown common distortion implementation')
 # Wave memory is mutable. Loader words are not an audio-visit resource.
 wave=[0]*258;waveMask=bytes(258)
 folding=[e[0x5bf54+i] for i in range(518)];foldingMask=bytes([1])*518
 rectifier=[e[0x46cc1+i] for i in range(64)]
 recipe=dict(selectors=selectors,common_body=0x56b80,wave_aperture=[0x40042,0x40143],folding_aperture=[0x5bf54,0x5c159],wave_scope='Unavailable without actual memory epoch',static_scope='Firmware folding and rectifier tables; actual live observations checked separately')
 if live_context is not None:
  data=json.loads(Path(live_context).read_text());require(data['schema']=='virion-ti2-distortion-common-context-v1' and data['firmware_sha256']==FIRMWARE_SHA256,'Mismatched live firmware context')
  require(data['diagnostics']['mmu_mappings']==2 and data['diagnostics']['emulator_faults']==0,'Unqualified original context')
  snapshot=next(row for row in data['snapshots'][epoch]['cores'] if row['core']==core)['words'];require(len(snapshot)==863,'Invalid original snapshot')
  wave=snapshot[20:278];folding=snapshot[278:796];rectifier=snapshot[796:860];waveMask=bytes([1])*258
  recipe.update(live_context_sha256=sha256(Path(live_context)),epoch=epoch,core=core,wave_scope='Actual observed memory epoch; publish updated cells when mutable waveform memory changes',control_context=snapshot[860:])
 words=wave+folding+[e[0x45449+i] for i in range(18)]+rectifier+[e[at+i] for at in (0x5bca7,0x5bcb3,0x5bcb6,0x5bcb9,0x5bcbc,0x5bcbf) for i in range(3)]
 require(len(words)==876 and all(0<=v<=0xffffff for v in words),'Invalid common resource')
 return struct.pack('<8I',0x4d434456,2,258,518,18,64,0x56b80,len(words))+b''.join(v.to_bytes(3,'little') for v in words)+waveMask+foldingMask,recipe

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);p.add_argument('--live-context',type=Path);p.add_argument('--epoch',type=int,default=0);p.add_argument('--core',type=int,choices=(0,1),default=0);a=p.parse_args();require(not a.output.exists(),'Use a fresh private output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware');_,_,m,origin=extract(a.firmware.read_bytes());payload,recipe=recover(m,a.live_context,a.epoch,a.core);a.output.mkdir(parents=True);(a.output/'common.bin').write_bytes(payload);write_json(a.output/'recipe.json',recipe);write_json(a.output/'receipt.json',dict(**origin,resource_sha256=sha256(a.output/'common.bin'),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
