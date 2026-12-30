#!/usr/bin/env python3
"""Recover the six original56C09 nested distortion resource neighborhoods."""
import argparse,struct,json
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_main_graph_plan import recover as graph_rows
BASE=0x555ff
COUNT=0x55863-BASE
def recover(memory,live_context=None,epoch=0,core=0):
 e=memory['EXTERNAL'];rows=graph_rows(memory)
 require(all(rows[2]['choices'][s]['body']==0x56c09 for s in range(20,26)),'Unknown outer distortion body')
 entries=[0x5560f,0x55661,0x556b0,0x5570c,0x55777,0x557c1]
 require([e[0x56b69+i] for i in range(6)]==[0x400000|a for a in entries],'Unknown nested distortion dispatch')
 require([e[0x55860+i] for i in range(3)]==[0x5581f,64,0x120000],'Unknown nonlinear record')
 require([e[0x5bca7+i] for i in range(3)]==[0x5c0d8,1,0x60000],'Unknown Wide record')
 words=[e.get(BASE+i,0) for i in range(COUNT)];known=bytes(int(BASE+i in e) for i in range(COUNT));wide=[e[0x5bca7+i] for i in range(3)]
 context={}
 if live_context is not None:
  data=json.loads(Path(live_context).read_text());require(data['schema']=='virion-ti2-distortion-spice-context-v1' and data['firmware_sha256']==FIRMWARE_SHA256,'Mismatched original context');require(data['diagnostics']['mmu_mappings']==2 and data['diagnostics']['emulator_faults']==0,'Unqualified original context')
  snapshot=next(row for row in data['snapshots'][epoch]['cores'] if row['core']==core)['words'];require(len(snapshot)==638,'Invalid original snapshot');words=snapshot[20:632];wide=snapshot[632:635];known=bytes([1])*COUNT;context=dict(live_context_sha256=sha256(Path(live_context)),epoch=epoch,core=core,callback_sources=snapshot[635:638],scope='Actual observed memory epoch; publish changed words on each later visit')
 payload=struct.pack('<8I',0x50534456,1,BASE,COUNT,0x56c09,20,25,0x5581f)+b''.join(w.to_bytes(3,'little') for w in words)+known+b''.join(w.to_bytes(3,'little') for w in wide)
 return payload,dict(selectors=list(range(20,26)),nested_programs=entries,context=context,body=0x56c09,aperture=[BASE,BASE+COUNT-1],initialized=sum(known),unknown=COUNT-sum(known),scope='Loader initialized neighborhood; unavailable holes remain masked. Caller must publish changed mutable cells at actual visit.')
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);p.add_argument('--live-context',type=Path);p.add_argument('--epoch',type=int,default=0);p.add_argument('--core',type=int,choices=(0,1),default=0);a=p.parse_args();require(not a.output.exists(),'Use fresh output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware');_,_,m,origin=extract(a.firmware.read_bytes());payload,recipe=recover(m,a.live_context,a.epoch,a.core);a.output.mkdir(parents=True);(a.output/'spice.bin').write_bytes(payload);write_json(a.output/'recipe.json',recipe);write_json(a.output/'receipt.json',dict(**origin,resource_sha256=sha256(a.output/'spice.bin'),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
