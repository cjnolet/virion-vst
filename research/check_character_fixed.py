#!/usr/bin/env python3
"""Original fixed Character graph differential with authenticated two-rate banks."""
import argparse
from pathlib import Path
import struct
import subprocess
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace
from reconstruct_dsp import reconstruct
from extract_effect_presets import require


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('command-words','fixed-44100','fixed-48000','original-source','original-build','dsp-include','output'):
        p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--ubsan',action='store_true')
    a=p.parse_args();root=Path(__file__).resolve().parents[1]
    require(not a.output.exists(),'Use a fresh receipt')
    require(sha256(a.command_words)=='1fd456eb3d3f6f9ec3048a68886a84ac1f98a4ef68a9beabbccb36af06f3ae13','Unexpected decoded firmware')
    banks=(a.fixed_44100,a.fixed_48000)
    for bank,digest in zip(banks,('6401573d37c6328d825e1824a62f84ba948f5efd0125c43c87cc2db2ef2ba880','e2cf65de98215f3e46550e44ec891af6762a3965513c4de4f8e11eced33ad5b6')):
        require(sha256(bank)==digest,'Unexpected original-instruction coefficient bank')
    _,memory=reconstruct([int(word,16) for word in a.command_words.read_text().split()])
    source=root/'comparison/reference/character_graph_check.cpp'
    report=dict(command_words_sha256=sha256(a.command_words),fixed_sha256=[sha256(b) for b in banks],source_sha256=sha256(source),driver_sha256=sha256(Path(__file__)),runs=[],scope='Original fixed Character constructors, stereo graphs, gain and histories with original two-rate coefficient banks; not original lifecycle or complete playback')
    def run(name,command,original=False):
        result=subprocess.run(list(map(str,command)),text=True,capture_output=True,timeout=240)
        report['runs'].append(dict(name=name,command=list(map(str,command)),exit=result.returncode,stdout=result.stdout,stderr=result.stderr))
        print(name,result.returncode,flush=True)
        require(result.returncode==0,'Fixed Character checker failed')
        if original:require(result.stdout.count('MMU based DSP memory setup successful')==1 and not result.stderr,'Unqualified MMU/diagnostics')
    try:
        with audio_workspace() as scratch:
            report['scratch']=str(scratch);seed=scratch/'seed'
            with seed.open('w') as stream:
                for area,name in enumerate(('P','X','Y')):
                    for address,value in memory[name].items():stream.write(f'{area:x} {address:x} {value:x}\n')
                for address,value in memory['EXTERNAL'].items():stream.write(f'0 {address:x} {value:x}\n')
            cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp';binary=scratch/'fixed'
            flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(a.dsp_include),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',str(cpu),'-isystem',str(cpu/'asmjit/src')]
            mode=['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else ['-O2']
            archives=[libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a']
            report['libraries_sha256']={str(lib):sha256(lib) for lib in archives}
            run('build',['c++',*flags,*mode,source,*archives,'-lpthread','-o',binary]);report['binary_sha256']=sha256(binary)
            for rate,bank in zip((44100,48000),banks):
                data=bank.read_bytes();require(len(data)==272 and struct.unpack_from('<I',data,8)[0]==rate,'Malformed fixed bank')
                values=[int.from_bytes(data[i:i+3],'little',signed=True) for i in range(32,len(data),3)]
                fixture=scratch/str(rate);fixture.write_text(''.join(str(selector)+' '+' '.join(map(str,values[16*i:16*i+16]))+'\n' for i,selector in enumerate((1,2,4,5,6))))
                run(str(rate),[binary,'--seed',seed,fixture],original=True)
    finally:
        report['scratch_removed']=not scratch.exists();write_json(a.output,report)


if __name__=='__main__':main()
