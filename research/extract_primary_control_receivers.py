#!/usr/bin/env python3
"""Extract private TI2 primary receiver curves and waveform descriptor records."""
import struct
from extract_control_receivers import recover as bindings,resource as metadata
CALLBACKS={17:0x4fc50,18:0x4fc5f,19:0x4fd06,20:0x4fbea,21:0x4fc2c,22:0x4fc53,23:0x4fc62,24:0x4fd21,25:0x4fc0b,26:0x4fb9b,31:0x4fc33,33:0x4fca2}
def recover(memory):
 e=memory['EXTERNAL'];p={**e,**memory['P']};rows=bindings(memory)
 if any(rows[i]['callback']!=address for i,address in CALLBACKS.items()):raise ValueError('Unknown primary receiver identities')
 if p[0x1b9]!=0x21c600 or p[0x4fd13]!=0x0acc40 or p[0x4fce7]!=0x0140c0:raise ValueError('Unknown primary receiver arithmetic')
 words=[*[e[a] for a in range(0x40002,0x40084)],*[e[a] for a in range(0x59280,0x5928d)],*[e[a] for a in range(0x46a7f,0x46a88)],*[e[a] for a in range(0x46d05,0x46d26)],*[memory['X'][a] for a in range(0xb2a,0xb2d)],*[memory['Y'][a] for a in range(0xb2a,0xb2d)]]
 return struct.pack('<8I',0x52504356,1,65,13,9,33,3,0)+b''.join((w&0xffffff).to_bytes(3,'little') for w in words),metadata(rows)
if __name__=='__main__':
 import argparse
 from pathlib import Path
 from extract_effect_presets import extract
 from dsp_lab.provenance import sha256,write_json
 ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('firmware',type=Path);ap.add_argument('--output',type=Path,required=True);a=ap.parse_args()
 if a.output.exists():raise ValueError('Use a fresh private output')
 _,_,memory,origin=extract(a.firmware.read_bytes());payload,bindings=recover(memory);a.output.mkdir(parents=True)
 (a.output/'primary.bin').write_bytes(payload);(a.output/'receivers.bin').write_bytes(bindings)
 write_json(a.output/'receipt.json',dict(**origin,scope='Private primary receiver curves and descriptor records; not complete playback',extractor_sha256=sha256(Path(__file__)),resources={p.name:sha256(p) for p in a.output.glob('*.bin')}))
