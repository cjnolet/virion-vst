#!/usr/bin/env python3
"""Extract authenticated private Classic Chorus mix/control resources."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256

def recover(memory):
 e=memory['EXTERNAL'];p={**e,**memory['P']}
 anchors={0x5654e:0x56388,0x5654f:0x457dfb,0x56550:0x566a9,0x56552:0x56e10,0x56e10:6,0x56e12:0x56e30,0x56e27:0xbf080,0x56e28:0x50bb1,0x50bb1:0xb74ce,0x50bdd:0x05f425,0x50bde:0x3ff,0x50bf5:0xbf080,0x50bf6:0x50c13,0x50c28:0x063f80,0x50c85:0x240000,0x50c87:0x58,0x56397:0xbf080,0x56398:0x51161,0x5639b:0xbf080,0x5639c:0x50773,0x5639f:0xbf080,0x563a0:0x509d6,0x5143f:0x0a718e,0x51440:0x93}
 require(all(p.get(at)==value for at,value in anchors.items()),'Unknown Chorus or adjacent classic subchain')
 for raw,callback in ((103,0x56e3c),(104,0x56e47),(105,0x50c66),(106,0x50c7a),(107,0x50c4d),(108,0x50c43),(109,0x50c5c),(110,0x50c80),(111,0x56e5a),(167,0x5143e)):
  require(e.get(0x47b52+2*raw)==callback,'Unknown original receiver')
 words=[]
 for at in range(0xb4b,0xb4e):words += [memory['X'][at],memory['Y'][at]]
 words += [e[0x4696c]]+[e[0x46992+i] for i in range(6)]
 return struct.pack('<8I',0x48435656,1,0x50bb1,3,2,6,1,13)+b''.join(w.to_bytes(3,'little') for w in words)

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args();require(not a.output.exists(),'Use fresh private output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
 _,_,memory,origin=extract(a.firmware.read_bytes());a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(recover(memory));write_json(a.output.with_suffix('.json'),dict(**origin,resource_sha256=sha256(a.output),extractor_sha256=sha256(Path(__file__)),scope='Classic Chorus1 component resources; separate literal MAIN5654E EQ/Phaser subchain is not part of Chorus'))
if __name__=='__main__':main()
