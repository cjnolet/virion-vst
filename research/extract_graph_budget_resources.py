#!/usr/bin/env python3
"""Extract private governor curves and loader defaults; not live boot state."""
import argparse
from pathlib import Path
from dsp_lab.firmware import sign_extend
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require

def recover(memory):
    e=memory['EXTERNAL'];p={**e,**memory['P']}
    anchors={0x548fa:0x56f000,0x548fb:0x55248,0x5490e:0x2000e6,
             0x5490f:0x2000a2,0x549a6:0x46f000,0x549a7:0x548ce,
             0x549e7:0x240000,0x55267:0x44f000,0x55268:0x5524a}
    require(all(p.get(a)==v for a,v in anchors.items()),'Unexpected original graph budget/ring instructions')
    tables=[]
    for start in (0x54a7b,0x54a8f,0x54aa6):
        require(e[start]==0xffffff,'Unknown load-table sentinel')
        rows=[];at=start+1
        for _ in range(16):
            ordinate,callback,upper=(e[at+i] for i in range(3))
            require(callback in (0x101,0x54ab6,0x56268,0x56274),'Unknown load action')
            rows.append(dict(ordinate=sign_extend(ordinate,24),callback=callback,upper=upper))
            at+=3
            if upper==0x7fffff:break
        else:raise ValueError('Unterminated load table')
        tables.append(rows)
    return dict(scope='Authenticated loader-resource snapshot; live rate/boot/owner state separately required',
        thresholdTable=[sign_extend(e[0x548e1+i],24) for i in range(9)],
        fastCoefficient=sign_extend(e[0x548df],24),slowCoefficient=sign_extend(e[0x548e0],24),
        graphCostCoefficient=sign_extend(e[0x548d5],24),loadProfiles=tables)

def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('firmware',type=Path);parser.add_argument('--output',type=Path,required=True)
    a=parser.parse_args();require(not a.output.exists(),'Use fresh private resource path')
    _,_,memory,provenance=extract(a.firmware.read_bytes())
    resource=recover(memory);a.output.parent.mkdir(parents=True,exist_ok=True)
    write_json(a.output,dict(schema='virion-graph-budget-resource-v1',private=True,**provenance,extractor_sha256=sha256(Path(__file__)),**resource))
    print('Authenticated private graph budget resource '+sha256(a.output))
if __name__=='__main__':main()
