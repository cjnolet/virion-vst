#!/usr/bin/env python3
"""Extract private TI2 POSTMIX route descriptors; no gain assumptions."""
import argparse
from pathlib import Path
from dsp_lab.firmware import read_hex_words,sign_extend
from dsp_lab.provenance import sha256,write_json
from reconstruct_dsp import reconstruct


def extract(words):
    _,memory=reconstruct(words)
    e=memory['EXTERNAL'];p={**e,**memory['P']}
    anchors={0x50503:0x56f000,0x50504:0x46d2b,0x50506:0x02a4f7,
             0x5052d:0x0bf080,0x5052e:0x505dc,0x5052c:0x3d0300,
             0x505d0:0x248000,0x505d1:0x02bca4,0x505d4:0x02c4e4,
             0x505dc:0x0a71d5,0x505df:0x3a1f00,0x505f0:0x0c1e68,
             0x50639:0x0b7184,0x50641:0x0c1e68,
             0x55440:0x0201d5,0x55441:0x46f400,0x55442:0x20,
             0x15a:0x4c9600,0x15e:0x2000aa,0x166:0x4ce6a6,0x167:0x2000a2,
             0x520bd:0x66f400,0x520be:0x5bbfd,0x520bf:0x0d015a,
             0x38:0x0d0d5e,0xd62:0x0407c7,0xd66:0x07e762,
             0x552ab:0x0209ee,0x552ac:0x0211af,0x563cd:0x0bf080,0x563ce:0x50503}
    for a,w in anchors.items():
        if p.get(a)!=w:raise ValueError(f'Unrecognized POSTMIX instruction {a:x}')
    descriptors=[];routes=[]
    for index in range(18):
        encoded=e[0x51f68+index];address=encoded&0x0fffff
        indices=[]
        for d in (address,address+(5 if encoded&0x400000 else 0)):
            item=dict(address=d,callback=e[d],coefficient_address=e[d+2],lane=e[d+1])
            if item['lane']>=32 or item['callback'] not in (0x55440,0x55452):raise ValueError('Unsupported descriptor shape')
            if e[d+3] or e[d+4]:raise ValueError('Unexpected initial output descriptor activity')
            if item not in descriptors:descriptors.append(item)
            indices.append(descriptors.index(item))
        routes.append(dict(encoded=encoded,left=indices[0],right=indices[1]))
    if e[0x5bbfd]!=32:raise ValueError('Unexpected master-volume table size')
    master=[sign_extend(e[0x5bbfe+i],24) for i in range(33)]
    if master[0]!=0 or master[-1]!=8388607:raise ValueError('Unexpected master-volume endpoints')
    return descriptors,routes,master


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command_words',type=Path);parser.add_argument('output',type=Path)
    args=parser.parse_args();descriptors,routes,master=extract(read_hex_words(args.command_words.read_text(),word_bits=24))
    text=f'VIRION_TI2_POSTMIX 2 {len(descriptors)}\n'
    text+=''.join(f"{d['address']} {d['callback']} {d['coefficient_address']} {d['lane']}\n" for d in descriptors)
    text+=''.join(f"{r['encoded']} {r['left']} {r['right']}\n" for r in routes)
    text+='\n'.join(map(str,master))+'\n'
    args.output.write_text(text)
    write_json(Path(str(args.output)+'.json'),dict(schema=1,private=True,source_sha256=sha256(args.command_words),
        resource_sha256=sha256(args.output),descriptors=len(descriptors),routes=len(routes),
        scope='Loader route identities and original callback shape; live master coefficients are not constants'))
    print(f'PASS private POSTMIX resource descriptors={len(descriptors)} routes={len(routes)}')


if __name__=='__main__':main()
