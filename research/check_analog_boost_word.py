#!/usr/bin/env python3
"""Compare original TI2 Analog Boost word coefficient words; no audio claim."""
import argparse
from pathlib import Path
import subprocess
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract
from extract_analog_boost_word import resource

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    inputs=parser.add_mutually_exclusive_group(required=True)
    inputs.add_argument('--firmware',type=Path)
    inputs.add_argument('--command-words',type=Path)
    for name in ('original-source','original-build','dsp-include','output'):
        parser.add_argument('--'+name,type=Path,required=True)
    args=parser.parse_args();root=Path(__file__).resolve().parents[1]
    if args.output.exists():raise ValueError('Use a fresh receipt')
    if args.command_words:
        from reconstruct_dsp import reconstruct
        if sha256(args.command_words)!='1fd456eb3d3f6f9ec3048a68886a84ac1f98a4ef68a9beabbccb36af06f3ae13':
            raise ValueError('Unexpected decoded TI2 firmware')
        _,memory=reconstruct([int(word,16) for word in args.command_words.read_text().split()])
        provenance=dict(command_words_sha256=sha256(args.command_words))
    else:
        from extract_main_highpass import FIRMWARE_SHA256
        if sha256(args.firmware)!=FIRMWARE_SHA256:raise ValueError('Unexpected TI2 firmware')
        _,_,memory,provenance=extract(args.firmware.read_bytes())
    report=dict(**provenance,scope='Original Character0 coefficient/receiver/stereo retained vector/guard instruction differential; no complete preset or hardware claim',seed=500050,
        source_sha256={name:sha256(root/name) for name in ('include/virion/ti2_analog_boost_word.hpp','comparison/reference/analog_boost_word_check.cpp','tests/ti2_analog_boost_word_test.cpp','research/extract_analog_boost_word.py')},runs=[])
    def run(command):
        result=subprocess.run([str(x) for x in command],cwd=root,text=True,capture_output=True,timeout=180)
        row=dict(command=[str(x) for x in command],exit=result.returncode,stdout=result.stdout,stderr=result.stderr)
        report['runs'].append(row);print(result.returncode,result.stdout[-1000:],result.stderr[-1000:],flush=True)
        if result.returncode:raise RuntimeError('Analog Boost word checker failed')
        return row
    try:
        with audio_workspace() as scratch:
            seed=scratch/'seed';payload=scratch/'main-highpass.bin';payload.write_bytes(resource(memory));report['resource_sha256']=sha256(payload)
            with seed.open('w') as stream:
                for index,name in enumerate(('P','X','Y')):
                    for address,value in memory[name].items():stream.write(f'{index:x} {address:x} {value:x}\n')
                for address,value in memory['EXTERNAL'].items():stream.write(f'0 {address:x} {value:x}\n')
            cpu=args.original_source/'source/cpu/dsp56300/source';build=args.original_build
            flags=['/usr/bin/c++','-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(args.dsp_include),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            for name,mode in (('native',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])):
                binary=scratch/name
                run([*flags,*mode,root/'tests/ti2_analog_boost_word_test.cpp',root/'tests/allocation_probe.cpp','-o',binary]);run([binary])
            binary=scratch/'output-integration'
            run([*flags,'-O2',root/'tests/ti2_word_output_test.cpp',root/'tests/allocation_probe.cpp','-o',binary]);run([binary])
            for name,mode in (('original',['-O2']),('original-ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])):
                binary=scratch/name
                run([*flags,*mode,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/analog_boost_word_check.cpp',build/'dsp/dsp56kEmu/libdsp56kEmu.a',build/'dsp/dsp56kBase/libdsp56kBase.a',build/'dsp/asmjit/libasmjit.a','-lpthread','-o',binary])
                report['binary_sha256']=sha256(binary)
                row=run([binary,seed,payload]);report['mmu_mappings']=row['stdout'].count('MMU based DSP memory setup successful')
                if report['mmu_mappings']!=1 or row['stderr']:raise RuntimeError('Original interpreter MMU/fault gate failed')
    finally:
        report['scratch_removed']=not scratch.exists();write_json(args.output,report)
if __name__=='__main__':main()
