#!/usr/bin/env python3
"""Recover authenticated private LFO descriptor coefficient resources."""
import struct
from extract_control_receivers import recover as bindings,resource as metadata
CALLBACKS={67:0x4f731,68:0x4f735,69:0x4f748,70:0x4f759,71:0x4f741,72:0x4f75d,73:0x4f744,146:0x4f761,79:0x4f766,80:0x4f76a,81:0x4f77e,82:0x4f790,83:0x4f776,84:0x4f795,85:0x4f779,147:0x4f799,135:0x4f79e,136:0x4f7a2,137:0x4f7ae,138:0x4f7b3,141:0x4f7bc,149:0x4f7b7,507:0x4f6d3}
def recover(memory):
 e=memory['EXTERNAL'];p={**e,**memory['P']};rows=bindings(memory)
 if any(rows[i]['callback']!=pc for i,pc in CALLBACKS.items()):raise ValueError('Unknown LFO receivers')
 if p[0x4f66e]!=0x0369c6 or p[0x56127]!=0x0374bf or p[0x4f6d3]!=0x0d01b5:raise ValueError('Unknown LFO descriptor laws')
 values=[e[a] for a in [*range(0x4696c,0x469db),*range(0x46992,0x46998),*range(0x48575,0x4858b),*range(0x56148,0x5618a)]]
 return struct.pack('<8I',0x4c435056,1,111,6,22,22,3,0)+b''.join((v&0xffffff).to_bytes(3,'little') for v in values),metadata(rows)

def main():
 import argparse
 from pathlib import Path
 from dsp_lab.provenance import sha256,write_json
 from extract_effect_presets import extract
 ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('firmware',type=Path);ap.add_argument('--output',type=Path,required=True);a=ap.parse_args()
 if a.output.exists():raise ValueError('Use a fresh private output directory')
 _,_,memory,origin=extract(a.firmware.read_bytes());payload,bindings=recover(memory);a.output.mkdir(parents=True)
 (a.output/'lfo.bin').write_bytes(payload);(a.output/'receivers.bin').write_bytes(bindings)
 write_json(a.output/'receipt.json',dict(**origin,scope='Private literal LFO curves, waveform callback identities, clock divisions/ratios and original receiver map; loader resources only',extractor_sha256=sha256(Path(__file__)),resources={p.name:sha256(p) for p in a.output.glob('*.bin')}))
if __name__=='__main__':main()
