#!/usr/bin/env python3
"""Compare original TI2 load/quality owner and physical oscillator cells; no audio claim."""
import argparse
from pathlib import Path
import subprocess
import importlib.metadata
import json
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract
from extract_quality_owner import recover,resource

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('firmware','original-source','original-build','dsp-include','output'):
        parser.add_argument('--'+name,type=Path,required=True)
    args=parser.parse_args();root=Path(__file__).resolve().parents[1]
    if args.output.exists():raise ValueError('Use a fresh receipt')
    if args.dsp_include.resolve()!=Path(get_include()).resolve():raise ValueError('Use this interpreter\'s installed DSP Lab C++ include')
    _,_,memory,provenance=extract(args.firmware.read_bytes())
    report=dict(**provenance,scope='Original load/quality owner, physical writes and instruction selection; not complete oscillator audio',seed=410041,
        source_sha256={name:sha256(root/name) for name in ('include/virion/ti2_quality_owner.hpp','comparison/reference/quality_owner_check.cpp','tests/ti2_quality_owner_test.cpp')},runs=[])
    report['dsp_lab_install']=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json'))
    report['header_sha256']={name:sha256(args.dsp_include/'dsp_lab'/name) for name in ('runtime_integer.hpp','words.hpp')}
    report['recipe_sha256']={name:sha256(root/name) for name in ('research/check_quality_owner.py','research/extract_quality_owner.py')}
    def run(command):
        result=subprocess.run([str(x) for x in command],cwd=root,text=True,capture_output=True,timeout=180)
        row=dict(command=[str(x) for x in command],exit=result.returncode,stdout=result.stdout,stderr=result.stderr)
        report['runs'].append(row);print(result.returncode,result.stdout[-1000:],result.stderr[-1000:],flush=True)
        if result.returncode:raise RuntimeError('quality owner checker failed')
        return row
    try:
        with audio_workspace() as scratch:
            seed=scratch/'seed'
            with seed.open('w') as stream:
                for index,name in enumerate(('P','X','Y')):
                    for address,value in memory[name].items():stream.write(f'{index:x} {address:x} {value:x}\n')
                for address,value in memory['EXTERNAL'].items():stream.write(f'0 {address:x} {value:x}\n')
            resource_path=scratch/'quality.bin';resource_path.write_bytes(resource(recover(memory)))
            report['resource_sha256']=sha256(resource_path)
            cpu=args.original_source/'source/cpu/dsp56300/source';build=args.original_build
            flags=['/usr/bin/c++','-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(args.dsp_include),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            for name,mode in (('native',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])):
                binary=scratch/name
                run([*flags,*mode,root/'tests/ti2_quality_owner_test.cpp',root/'tests/allocation_probe.cpp','-o',binary]);run([binary])
            binary=scratch/'original'
            run([*flags,'-O2','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/quality_owner_check.cpp',build/'dsp/dsp56kEmu/libdsp56kEmu.a',build/'dsp/dsp56kBase/libdsp56kBase.a',build/'dsp/asmjit/libasmjit.a','-lpthread','-o',binary])
            report['binary_sha256']=sha256(binary)
            row=run([binary,seed,resource_path]);report['mmu_mappings']=row['stdout'].count('MMU based DSP memory setup successful')
            if report['mmu_mappings']!=1 or row['stderr']:raise RuntimeError('Original interpreter MMU/fault gate failed')
    finally:
        report['scratch_removed']=not scratch.exists();write_json(args.output,report)
if __name__=='__main__':main()
