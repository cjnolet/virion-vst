#!/usr/bin/env python3
"""Authenticate the original primary distortion legacy callback and tables."""
import argparse,struct,json
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_main_graph_plan import recover as graph_rows
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_biquad_denominator import resource as denominator_resource
from extract_main_highpass import resource as first_order_resource

def control_resource(memory):
 e=memory['EXTERNAL'];x=memory['X']
 words=[e[0x5ba8a+i] for i in range(65)]+[x[0x1f05],x[0x1f15],e[0x5ac78],e[0x5ac77],x[0x1f16],x[0x1e74],x[0x1e73],x[0x1f10]]
 return struct.pack('<8I',0x43434456,1,65,73,0x5ac7a,0x56b80,0x595f1,228)+first_order_resource(memory)+denominator_resource(memory)+b''.join(w.to_bytes(3,'little') for w in words)

def recover(memory,live_context=None,epoch=0,core=0):
 e=memory['EXTERNAL'];p={**e,**memory['P']};rows=graph_rows(memory)
 require(rows[2]['table']==0x56b39 and rows[2]['raw']==228,'Wrong distortion family')
 require(rows[4]['table']==0x57323 and rows[4]['maximum']==3,'Unexpected distinct postWatch family')
 for selector in range(1,5):require(rows[2]['choices'][selector]['body']==0x56b80,'Unexpected primary distortion graph')
 require([e[0x56b54+i] for i in range(5)]==[25,0x5e6b0,0x56c64,0x56c64,0x56c64],'Unexpected inner distortion dispatch')
 anchors={0x56c5b:0x0bf080,0x56c5c:0x506de,0x506de:0x02c9de,0x50702:0x0bf080,0x50703:0x5042a,0xb62:0x0294fe,0xb7b:0xf181de,0xb7c:0x2106da,0xb88:0x576500,0xb89:0xc}
 require(all(p[a]==v for a,v in anchors.items()),'Unknown primary distortion implementation')
 centers=(0x4555b,0x4575d,0x4595f,0x45b61);gain=(0x45425,0x4542e,0x45437,0x45440)
 for i in range(4):require([e[0x453e4+4*i+j] for j in range(4)]==[256,centers[i],0xb62,gain[i]],'Unknown primary transfer record')
 # The central four contiguous curve arrays are immutable loader data. Outside
 # that bank even populated loader words can be mutable OS state after boot.
 # A loader-only resource never certifies that wider address aperture.
 initialized=[a+j in e and 0x4545b<=a+j<=0x45c62 for a in centers for j in range(-512,514)]
 neighborhood=[e[a+j] if known else 0 for (a,j),known in zip(((a,j) for a in centers for j in range(-512,514)),initialized)]
 mask=bytes(initialized)
 if live_context is not None:
  data=json.loads(Path(live_context).read_text());require(data['firmware_sha256']==FIRMWARE_SHA256,'Mismatched live firmware')
  require(data['diagnostics']['mmu_mappings']==2 and data['diagnostics']['emulator_faults']==0,'Unqualified original context')
  rows=data['snapshots'][epoch]['cores'];snapshot=next(row for row in rows if row['core']==core)
  neighborhood=snapshot['words'][20:];require(len(neighborhood)==4104 and all(0<=v<=0xffffff for v in neighborhood),'Invalid neighborhood')
  mask=bytes([1])*4104
 words=neighborhood+[e[0x4541c+i] for i in range(9)]+[e[a+i] for a in gain for i in range(9)]
 header=(0x57434456,2,4,1026,9,0xb62,0x506de,len(words))
 recipe=dict(distortion_table=0x56b39,distortion_raw=228,common_graph=0x56b80,inner_table=0x56b54,legacy_callback=0x506de,audio_kernel=0xb62,selectors=[1,2,3,4],distinct_postWatch_table=0x57323,curve_centers=centers,curve_relative_range=[-512,513],gain_tables=gain,drive_table=0x4541c)
 recipe['unknown_words']=mask.count(0)
 recipe['unknown_policy']='Only immutable central curve bank4545B..45C62 certified by loader; wider addresses unavailable even when populated. Zero placeholders are never consumed. Live snapshots supply actual words at their explicit visit epoch.'
 if live_context is not None:recipe.update(live_context_sha256=sha256(Path(live_context)),epoch=epoch,core=core,resource_scope='Actual observed per-visit memory neighborhood; mutable neighboring OS words are not a universal static curve bank')
 return struct.pack('<8I',*header)+b''.join(w.to_bytes(3,'little') for w in words)+mask,recipe

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);p.add_argument('--live-context',type=Path);p.add_argument('--epoch',type=int,default=0);p.add_argument('--core',type=int,choices=(0,1),default=0);a=p.parse_args();require(not a.output.exists(),'Use a fresh private output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
 _,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=recover(memory,a.live_context,a.epoch,a.core);a.output.mkdir(parents=True);(a.output/'classic.bin').write_bytes(payload);(a.output/'controls.bin').write_bytes(control_resource(memory));write_json(a.output/'recipe.json',recipe);write_json(a.output/'receipt.json',dict(**origin,resource_sha256=sha256(a.output/'classic.bin'),controls_sha256=sha256(a.output/'controls.bin'),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
