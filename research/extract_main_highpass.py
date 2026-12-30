#!/usr/bin/env python3
"""Recover private original MAIN HP curve and shared source cells."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
FIRMWARE_SHA256='8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a'
HEADER=(0x50484d56,1,258,2,0x4f0bc,0x1f04,0x594a8,0x594cd)
def resource(memory):
    data=memory['EXTERNAL'];x=memory['X']
    anchors={0x56557:0x594a2,0x56558:0x4f0bc,0x56559:0x1f04,0x5655a:0x4594cd,
      0x594a2:0x594a8,0x594a8:0x60db00,0x594b2:0x5988e,0x594cd:0x2000f0,0x594ce:0x2000fc}
    require(all(data.get(a)==v for a,v in anchors.items()),'Unexpected MAIN HP instructions/arguments')
    words=[data[0x5988e+i] for i in range(258)]+[data[0x4f0bc],x[0x1f04],data[0x4f059],data[0x4f05d]]
    return struct.pack('<8I',*HEADER)+b''.join(w.to_bytes(3,'little') for w in words)
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
    require(not a.output.exists(),'Use a fresh private output')
    require(sha256(a.firmware)==FIRMWARE_SHA256,'Unrecognized original TI2 firmware')
    _,_,memory,provenance=extract(a.firmware.read_bytes());data=resource(memory)
    a.output.mkdir(parents=True);payload=a.output/'main-highpass.bin';payload.write_bytes(data)
    write_json(a.output/'receipt.json',dict(**provenance,resource_sha256=sha256(payload),bytes=len(data),extractor_sha256=sha256(Path(__file__)),scope='Loader MAIN HP curve/source cells; live source ownership requires boot observations'))
if __name__=='__main__':main()
