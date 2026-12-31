#!/usr/bin/env python3
"""Compare the shipped private fixed Character banks with original DSP audio."""
import argparse
import json
import struct
import subprocess
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract, require
from extract_biquad_denominator import FIRMWARE_SHA256


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('firmware','resource','original-source','original-build','output'):
        p.add_argument('--'+name,type=Path,required=True)
    a=p.parse_args();root=Path(__file__).resolve().parents[1]
    require(not a.output.exists(),'Use a fresh receipt')
    require(sha256(a.firmware)==FIRMWARE_SHA256,'Unrecognized firmware')
    _,_,memory,origin=extract(a.firmware.read_bytes())
    data=a.resource.read_bytes()
    require(struct.unpack_from('<4I',data)==(0x45434856,1,2,64),'Wrong Character bundle')
    libraries=[a.original_build/'dsp'/name for name in (
        'dsp56kEmu/libdsp56kEmu.a','dsp56kBase/libdsp56kBase.a','asmjit/libasmjit.a')]
    provenance=json.loads((a.original_build/'provenance.json').read_text())
    for lib in libraries:
        require(sha256(lib)==provenance['libraries_sha256'][str(lib.relative_to(a.original_build))],'Archive provenance mismatch')
    report=dict(**origin,scope='Original instruction audio comparison for the actual private Vintage1/2, Pad/Lead/Bass playback banks at both rates; filter construction/retained histories and gain ramps, not complete preset/host parity',
                resource_sha256=sha256(a.resource),runs=[])
    try:
        with audio_workspace() as scratch:
            internal=scratch/'internal';external=scratch/'external'
            internal.write_text('\n'.join(f'{memory["P"].get(i,0):x}' for i in range(max(memory['P'])+1)))
            external.write_text('\n'.join(f'{memory["EXTERNAL"].get(i,0):x}' for i in range(0x4f000,max(memory['EXTERNAL'])+1)))
            cpu=a.original_source/'source/cpu/dsp56300/source';binary=scratch/'check'
            source=root/'comparison/reference/character_graph_check.cpp'
            command=['c++','-O2','-std=c++17','-DDSP56K_FORCE_INTERPRETER','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC',
                     '-I'+str(root/'include'),'-I'+str(get_include()),'-isystem',str(cpu),'-isystem',str(cpu/'asmjit/src'),
                     '-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1',
                     str(source),*map(str,libraries),'-lpthread','-o',str(binary)]
            subprocess.run(command,check=True,capture_output=True,text=True)
            report['source_sha256']=sha256(source);report['binary_sha256']=sha256(binary)
            for slot,rate in enumerate((44100,48000)):
                bank=data[16+slot*272:16+(slot+1)*272]
                require(struct.unpack_from('<3I',bank)==(0x43464856,1,rate),'Wrong fixed bank')
                fixture=scratch/'coefficients'
                words=[int.from_bytes(bank[i:i+3],'little',signed=True) for i in range(32,272,3)]
                fixture.write_text('\n'.join(' '.join(map(str,[selector,*words[i*16:(i+1)*16]]))
                    for i,selector in enumerate((1,2,4,5,6))))
                result=subprocess.run([str(binary),str(internal),str(external),str(fixture)],capture_output=True,text=True,timeout=120)
                report['runs'].append(dict(rate=rate,exit=result.returncode,stdout=result.stdout,stderr=result.stderr))
                require(result.returncode==0 and not result.stderr and
                        result.stdout.count('MMU based DSP memory setup successful')==1,'Original comparison failed: '+result.stderr+result.stdout)
                print(rate,result.stdout.splitlines()[-1],flush=True)
    finally:
        report['scratch_removed']=not scratch.exists()
        a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)


if __name__=='__main__':main()
