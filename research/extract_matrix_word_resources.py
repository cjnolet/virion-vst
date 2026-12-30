#!/usr/bin/env python3
"""Extract private TI2 dynamic matrix source descriptors and note waveform."""
import struct
from extract_effect_presets import extract,require

def resource(memory):
    e=memory['EXTERNAL'];p={**e,**memory['P']}
    require(p[0x564af]==0x0d0c79 and p[0x564b2]==0x0d037b,'Unexpected source service')
    require(p[0x1ef]==0x0140c6 and p[0x1f0]==0xfffe00,'Unexpected source mask')
    data=[0x53574d56,1,40,16,0x481eb,0x48490,20,8]
    callbacks=[0x51e0a,0x51e0d,0x51e16,0x51e19,0x51e1c,0x51e1f,0x51e27,0x51e2f,0x51e3b,0x51e45,0x51e4d,0x51e54,0x51e5b,0x51e62,0x51e66,0x51e6a,0x51e80,0x51e96,0x51ead,0x51e10,0x51e13]
    for index in range(40):
        descriptor=e[0x481eb+index]+1;callback=e[descriptor];dynamic=p[callback]==0x208400
        if index>=19:require(callback==callbacks[index-19] and dynamic,'Unexpected dynamic source callback')
        data.extend((descriptor,callback,int(dynamic)))
    return struct.pack('<128I',*data)+b''.join(e[0x48490+i].to_bytes(3,'little') for i in range(16))

if __name__=='__main__':
    import argparse
    from pathlib import Path
    from dsp_lab.provenance import sha256,write_json
    a=argparse.ArgumentParser(description=__doc__);a.add_argument('firmware',type=Path);a.add_argument('--output',type=Path,required=True);args=a.parse_args()
    require(not args.output.exists(),'Use a fresh private output')
    _,_,memory,origin=extract(args.firmware.read_bytes());args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_bytes(resource(memory))
    write_json(args.output.with_suffix(args.output.suffix+'.json'),dict(**origin,resource_sha256=sha256(args.output),scope='Loader-state matrix source resources; no complete original renderer claim'))
