#!/usr/bin/env python3
"""Authenticated private TI2 load/quality profiles; loader snapshot, not boot state."""
import argparse
from pathlib import Path
import struct
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_graph_budget_resources import recover as budget

def recover(memory):
    p={**memory['EXTERNAL'],**memory['P']};e=memory['EXTERNAL']
    anchors={0x54a35:0x57f000,0x54a36:0x54a2f,0x54a59:0x380300,
             0x56274:0x24011b,0x56280:0x0bf080,0x56281:0x4f8e2,
             0x4f8d7:0x0ac476,0x4f8bb:0,0x4f8bc:0x12f400,
             0x4f8bd:0x469ca,0x4f8f4:0x44f400,0x4f90d:0x44f400}
    require(all(p.get(a)==w for a,w in anchors.items()),'Unrecognized original load/quality instructions')
    rows=budget(memory)['loadProfiles']
    return dict(profiles=rows,oscillatorPairs=[[e[0x469ca+2*i+j] for j in range(2)] for i in range(2)],
        instructions=[[p[a] for a in (0x4f925,0x4f927,0x4f928)],[p[a] for a in (0x4f926,0x4f929,0x4f92a)]])
def resource(r):
    words=[0x51554f57,1,3,16]
    for profile in r['profiles']:
        words.append(len(profile))
        for i in range(16):
            row=profile[i] if i<len(profile) else dict(ordinate=0,callback=0,upper=0)
            words.extend([row['ordinate']&0xffffff,row['callback'],row['upper']&0xffffff])
    words.extend(v&0xffffff for pair in r['oscillatorPairs'] for v in pair)
    words.extend(v for mode in r['instructions'] for v in mode)
    return struct.pack('<'+'I'*len(words),*words)
def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('firmware',type=Path);parser.add_argument('--output',type=Path,required=True)
    a=parser.parse_args();require(not a.output.exists(),'Use fresh private output')
    _,_,memory,provenance=extract(a.firmware.read_bytes());r=recover(memory);blob=resource(r)
    a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(blob)
    write_json(a.output.with_suffix('.json'),dict(private=True,schema='virion-quality-owner-v1',scope='Authenticated loader snapshot; actual startup/patch epoch separately required',**provenance,resource_sha256=sha256(a.output),**r))
if __name__=='__main__':main()
