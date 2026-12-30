#!/usr/bin/env python3
"""Authenticated original Tape Delay1–3 coefficient resources."""
import struct,hashlib
from pathlib import Path
from extract_effect_presets import require

def recover(memory):
 e=memory['EXTERNAL'];p={**e,**memory['P']}
 anchors={0x57323:3,0x57325:0x573a9,0x57326:0x574a6,0x57327:0x575bf,0x573ac:0x0573af,0x574a7:0x000004,0x575c4:0x057da5,0x5c1d3:0x64db00,0x5c4e2:0x60db00}
 require(all(p.get(a)==w for a,w in anchors.items()),'Unexpected Tape implementation')
 y={**e,**memory['Y']};addresses=[*range(0x5bbfd,0x5bcaa),*range(0x5e64b,0x5e6b0),*range(0x5ba8a,0x5bacb),*range(0x5f786,0x5fb87),*range(0x5be53,0x5bf55),*range(0x5a75f,0x5a7e0),0x55cc0,0x5e2e9,0x5e2ea,0x5e2eb,0x5c4c9,0x5c4ca,0x5ccaa,0x5c656,0x5bcaa,0x5bcab,0x5bcac]
 require(all(a in y for a in addresses),'Missing original Tape resource cell')
 payload=struct.pack('<8I',0x50415456,1,0x57323,1,3,64,len(addresses),0)+b''.join(y[a].to_bytes(3,'little') for a in addresses)
 template_hash={hex(lo):hashlib.sha256(b''.join(p[a].to_bytes(3,'little') for a in range(lo,hi))).hexdigest() for lo,hi in ((0x573af,0x574a5),(0x574ac,0x575be),(0x575c5,0x576df))}
 return payload,dict(template_sha256=template_hash,schema='virion-tape-delay-v1',selectors=[1,2,3],frames=64,word_count=len(addresses),entries=[0x573af,0x574ac,0x575c5])
