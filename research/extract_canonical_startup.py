#!/usr/bin/env python3
"""Extract authentic ordered TI2 loader stores, including bootstrap relocation."""
import argparse,struct
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from inspect_firmware import chunks,unpack,dsp_stream

HEADER=(0x43534256,1,0,0xd0c,0x51f8f,0x53c3b,0x551cc,0x57d5e)

def recover(firmware):
 _,_,_,origin=extract(firmware)
 require(origin['firmware_sha256']==FIRMWARE_SHA256,'Unknown firmware')
 outer=chunks(firmware);names=outer[0][2][1:].split(b'\0');image=unpack(chunks(outer[names.index(b'vti_2.bin')+1][2]),'F')
 _,base,boot,commands=dsp_stream(image);require(base==0x100 and len(boot)==71,'Unexpected original bootstrap')
 stores=[(2,base+i,value)for i,value in enumerate(boot)]
 # The original71-word bootstrap copies P100..146 into sharedP80000.
 require(boot[0x13:0x15]==[0x61f400,0x80000],'Original bootstrap relocation differs')
 stores.extend((2,0x80000+i,value)for i,value in enumerate(boot))
 at=0
 while at<len(commands):
  command,address,count=commands[at:at+3];at+=3
  if command==4:
   require(address==0xd0c and count==0xd0c and at==len(commands),'Unexpected original entry jump');break
  require(command in (0,1,2,3)and at+count<=len(commands),'Invalid command stream')
  values=commands[at:at+count];at+=count
  if command==3:values=[half for value in values for half in (value&0xfff000,(value<<12)&0xfff000)]
  area=(2,0,1,1)[command]
  require(address+len(values)<=0xc0000,'Loader store outside qualified physical aperture')
  stores.extend((area,address+i,value)for i,value in enumerate(values))
 require(stores and at==len(commands),'Missing entry jump')
 header=list(HEADER);header[2]=len(stores)
 payload=struct.pack('<8I',*header)+bytes.fromhex(FIRMWARE_SHA256)+b''.join(struct.pack('<3I',*record)for record in stores)
 return stores,payload,dict(**origin,ordered_loader_stores=len(stores),bootstrap_words=len(boot),bootstrap_relocation=0x80000,entry_address=0xd0c,scope='Authenticated ordered loader writes only; no live memory snapshot or zero-filled gaps')

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args();require(not a.output.exists(),'Use fresh private output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware')
 _,payload,origin=recover(a.firmware.read_bytes());a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(payload);write_json(a.output.with_suffix('.json'),dict(**origin,resource_sha256=sha256(a.output),resource_bytes=len(payload)))
if __name__=='__main__':main()
