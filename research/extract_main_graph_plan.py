#!/usr/bin/env python3
"""Authenticate MAIN selector data and private alias-port resources (no DSP code)."""
import argparse
from pathlib import Path
import struct
from dsp_lab.provenance import sha256, write_json
from extract_effect_presets import extract, require

# MAIN descriptor, source cell, selector table, canonical raw receiver.
ROWS=((0x56536,0x566b0,0x5ee7b,510),(0x56540,0x56698,0x576df,275),
      (0x56548,0x5669f,0x56b39,228),(0x5654f,0x566a9,0x56e10,103),
      (0x5656e,0x5668e,0x57323,266),(0x56577,0x566a6,0x57c74,282),
      (0x5657f,0x566b0,0x5ee7e,510))
HEADER=(0x4e4c5047,1,7,26)

def recover(memory):
    e=memory['EXTERNAL'];p={**e,**memory['P']}
    anchors={0x5654e:0x56388,0x56397:0x0bf080,0x56398:0x51161,0x5639b:0x0bf080,0x5639c:0x50773,0x5639f:0x0bf080,0x563a0:0x509d6,0x57dfb:0x60dc00,0x57dff:0x56e000,0x57e00:0x0c1c21,
             0x57e01:0x46da45,0x57e02:0x021000,0x57e03:0x57e655,
             0x57e04:0x027050,0x57e05:0x20000b,0x57e06:0x202a13,
             0x56557:0x594a2,0x5655b:0x5951f,0x5655e:0x5951f,
             0x56563:0x5af59,0x56567:0x5af59,0x5656b:0x5cbcf,
             0x56589:0x5cb7d,0x565a5:0x563c0}
    require(all(p.get(a)==v for a,v in anchors.items()),'Unexpected MAIN/selector implementation')
    result=[]
    for site,source,table,raw in ROWS:
        require([e[site+i] for i in range(4)]==[0x457dfb,source,0x1f04,table], 'Unexpected selector arguments')
        maximum=e[table];require(maximum<26,'Selector capacity exceeded')
        choices=[]
        for index in range(maximum+1):
            wrapper=e[table+1+index]&~0x400000
            require(p[wrapper]==0x61f400 and p[wrapper+2]==0x62f400 and p[wrapper+4]==0xaf080 and p[wrapper+5]==0x57da5,'Unknown wrapper')
            count=p[wrapper+1];body=p[wrapper+3]
            require(count in (2,4,6),'Unknown port geometry')
            ports=[e[body+i] for i in range(count)]
            require(all(v&0x800000 for v in ports),'Unexpected alias port')
            choices.append(dict(wrapper=wrapper,body=body,ports=ports,empty=e[body+count]==0x457dc4))
        result.append(dict(site=site,source=source,table=table,raw=raw,callback=e[0x47b52+2*raw],maximum=maximum,choices=choices))
    return result

def resource(rows):
    words=list(HEADER)
    for row in rows:
        words += [row[k] for k in ('site','source','table','raw','callback','maximum')]
        for i in range(26):
            if i>=len(row['choices']):words += [0]*10;continue
            c=row['choices'][i];words += [c['wrapper'],c['body'],len(c['ports']),int(c['empty']),*c['ports'],*([0]*(6-len(c['ports'])))]
    return struct.pack('<'+'I'*len(words),*words)

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('firmware',type=Path);ap.add_argument('--output',type=Path,required=True);a=ap.parse_args()
    require(not a.output.exists(),'Use fresh private path')
    _,_,memory,provenance=extract(a.firmware.read_bytes());rows=recover(memory)
    a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(resource(rows))
    write_json(a.output.with_suffix('.json'),dict(schema='virion-main-graph-plan-v1',**provenance,resource_sha256=sha256(a.output),extractor_sha256=sha256(Path(__file__)),rows=rows))
    print('Authenticated seven MAIN selectors; private resource sha256='+sha256(a.output))
if __name__=='__main__':main()
