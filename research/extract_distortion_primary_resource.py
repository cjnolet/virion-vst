#!/usr/bin/env python3
"""Bundle private complete Soft/Medium and optional startup-owned Light neighborhoods."""
import argparse,struct,subprocess
from pathlib import Path
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_distortion_classic_word import recover,control_resource

def resource(memory,light_words=None):
    primary,recipe=recover(memory);controls=control_resource(memory)
    # Loader-only v1 retains unavailable outer neighbors for1/4. v2 additionally
    # carries the separately qualified native startup-owned Light neighborhood.
    mask=primary[32+3*(4*1026+9+4*9):]
    require(all(v==1 for row in (1,2) for v in mask[row*1026:(row+1)*1026]),
            'Soft/Medium require complete immutable curve neighborhoods')
    if light_words is not None:
        require(len(light_words)==1026 and all(0<=word<=0xffffff for word in light_words),'Invalid native-owned Light row')
        primary=bytearray(primary);masks=32+3*(4*1026+9+4*9)
        for i,word in enumerate(light_words):
            if primary[masks+i]:require(int.from_bytes(primary[32+3*i:32+3*i+3],'little')==word,'Native owner changed a populated immutable curve word')
            primary[32+3*i:32+3*i+3]=word.to_bytes(3,'little');primary[masks+i]=1
        primary=bytes(primary)
    words=[memory['X'][at] for at in (0x1f04,0x1fa7)]
    size=32+len(controls)+len(primary)+6
    return struct.pack('<8I',0x50534456,2 if light_words is not None else 1,size,48000,1 if light_words is not None else 2,3,64,0x56b80)+controls+primary+b''.join(v.to_bytes(3,'little') for v in words),dict(
        scope='Startup-owned Light1 plus immutable Soft2/Medium3; Hard4 remains unavailable' if light_words is not None else 'Soft2/Medium3 static complete neighborhoods only; Light1/Hard4 outer words remain unavailable',
        primary_recipe=recipe,primary_recipe_scope='Base loader-only resource before optional native startup ownership',
        remaining_unknown_words=primary[32+3*(4*1026+9+4*9):].count(0),
        globals_sources=[0x1f04,0x1fa7],selector_receiver=0x50751,drive_receiver=0x50766)

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('firmware',type=Path);p.add_argument('--output',type=Path,required=True)
    p.add_argument('--include-light',action='store_true',help='include the actual native startup-owned Light neighborhood as resource v2')
    p.add_argument('--context',type=Path,help='qualified read-only Light/Hard/Wave observation protocol');a=p.parse_args()
    if a.include_light and a.context is None:p.error('--include-light requires --context')
    require(not a.output.exists(),'Use fresh private output');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware')
    _,_,memory,origin=extract(a.firmware.read_bytes());words=None;native_recipe=None;runs=[]
    if a.include_light:
        from dsp_lab.workspace import audio_workspace
        from dsp_lab.cpp import get_include
        from distortion_light_startup import prepare
        root=Path(__file__).resolve().parents[1]
        flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-O2','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
        def run(name,command):
            command=list(map(str,command));result=subprocess.run(command,capture_output=True,text=True,timeout=300)
            runs.append(dict(name=name,command=command,exit=result.returncode,stdout=result.stdout,stderr=result.stderr))
            require(result.returncode==0 and not result.stderr,name+' failed')
        with audio_workspace() as scratch:
            words,_,native_recipe=prepare(a.firmware.read_bytes(),a.context,scratch,flags,run)
        native_recipe['scratch_removed']=not scratch.exists();native_recipe['helper_sha256']=sha256(root/'research/distortion_light_startup.py')
    payload,recipe=resource(memory,words);a.output.mkdir(parents=True);target=a.output/'ti2-distortion-primary.bin';target.write_bytes(payload)
    write_json(a.output/'receipt.json',dict(**origin,recipe=recipe,native_recipe=native_recipe,runs=runs,resource_sha256=sha256(target),extractor_sha256=sha256(Path(__file__))))
if __name__=='__main__':main()
