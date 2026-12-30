#!/usr/bin/env python3
"""Extract authenticated private original noise-color/amount resources."""
import struct
from extract_control_receivers import recover as receiver_rows,resource as receiver_resource
from extract_effect_presets import require

def recover(memory):
    e=memory['EXTERNAL'];p={**e,**memory['P']};rows=receiver_rows(memory)
    require(rows[37]['callback']==0x4fe8d and rows[39]['callback']==0x4fe92,'Unexpected noise receivers')
    anchors={0x4fe5b:0x246000,0x4fe5c:0x2430d0,0x4fe60:0x200044,0x503b0:0x44f000,0x503d7:0x0af96b,0x503f8:0x0af96b}
    require(all(p[a]==w for a,w in anchors.items()),'Unexpected noise coefficient/filter instructions')
    words=[e[a] for a in range(0x46ac4,0x46ac9)]+[e[a] for a in range(0x46cc1,0x46d01)]+[e[a] for a in range(0x46d05,0x46d26)]
    return struct.pack('<8I',0x53494f4e,1,5,64,33,0x46ac4,0x46cc1,0x46d05)+b''.join(w.to_bytes(3,'little') for w in words),receiver_resource(rows)

if __name__=='__main__':
    import argparse
    from pathlib import Path
    from extract_effect_presets import extract
    from extract_main_highpass import FIRMWARE_SHA256
    from dsp_lab.provenance import sha256,write_json
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    require(not a.output.exists(),'Use a fresh private output')
    require(sha256(a.firmware)==FIRMWARE_SHA256,'Unrecognized original TI2 firmware')
    _,_,memory,origin=extract(a.firmware.read_bytes());data,metadata=recover(memory);a.output.mkdir(parents=True)
    (a.output/'noise.bin').write_bytes(data);(a.output/'receivers.bin').write_bytes(metadata)
    write_json(a.output/'receipt.json',dict(**origin,extractor_sha256=sha256(Path(__file__)),resources={p.name:sha256(p) for p in a.output.glob('*.bin')}))
