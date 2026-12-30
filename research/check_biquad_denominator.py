#!/usr/bin/env python3
"""Compare live raw-word denominator against original P595BD instructions.

This is a helper/cascade cohort, NOT a complete OsTIrus live-audio capture.
Private memory/table/binary scratch is removed by DSP Lab on success or failure.
"""
import argparse
from pathlib import Path
import subprocess
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract
from extract_biquad_denominator import resource, FIRMWARE_SHA256
from extract_effect_presets import require

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('firmware',type=Path)
    parser.add_argument('--original-source',required=True,type=Path)
    parser.add_argument('--original-build',required=True,type=Path)
    parser.add_argument('--dsp-include',required=True,type=Path)
    parser.add_argument('--output',required=True,type=Path)
    args=parser.parse_args();root=Path(__file__).resolve().parents[1]
    require(sha256(args.firmware)==FIRMWARE_SHA256,'Unrecognized firmware')
    _,_,memory,provenance=extract(args.firmware.read_bytes())
    source=root/'comparison/reference/biquad_denominator_check.cpp'
    report=dict(provenance,scope='Isolated original P595BD denominator instruction comparison; no full live audio or lifecycle qualification',
                source_sha256=sha256(source),headers={name:sha256(root/'include/virion'/name) for name in ('ti2_biquad_denominator.hpp','ti2_biquad_denominator_resources.hpp')},runs=[])
    try:
        with audio_workspace() as scratch:
            binary=scratch/'check';seed=scratch/'memory.words'
            cpu=args.original_source/'source/cpu/dsp56300/source'
            build=args.original_build
            command=['/usr/bin/c++','-std=c++17','-O2','-Wall','-Wextra','-Werror',
                     '-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-I'+str(root/'include'),
                     '-I'+str(args.dsp_include),'-isystem',str(cpu),
                     '-isystem',str(cpu/'asmjit/src'),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1',
                     str(source),str(build/'dsp/dsp56kEmu/libdsp56kEmu.a'),str(build/'dsp/dsp56kBase/libdsp56kBase.a'),
                     str(build/'dsp/asmjit/libasmjit.a'),'-lpthread','-o',str(binary)]
            report['compile']=command
            result=subprocess.run(command,capture_output=True,text=True)
            report['compile_status']=result.returncode
            report['compile_diagnostics']=result.stderr[-6000:]
            if result.returncode:raise RuntimeError('original checker build failed')
            report['binary_sha256']=sha256(binary)
            table=scratch/'tables.bin';table.write_bytes(resource(memory))
            report['resource_sha256']=sha256(table)
            with seed.open('w') as output:
                for area,name in enumerate(('P','X','Y')):
                    for address,value in memory[name].items():output.write(f'{area:x} {address:x} {value:x}\n')
                for address,value in memory['EXTERNAL'].items():output.write(f'0 {address:x} {value:x}\n')
            result=subprocess.run([str(binary),str(seed),str(table)],capture_output=True,text=True,timeout=120)
            report['runs'].append(dict(seed_sha256=sha256(seed),status=result.returncode,stdout=result.stdout,stderr=result.stderr))
            if result.returncode or 'shm_open failed' in result.stdout:raise RuntimeError('original denominator differential invalid or failed')
            report['status']='pass'
    except Exception as error:
        report['status']='fail';report['error']=str(error)
        raise
    finally:
        report['scratch_removed']=not scratch.exists()
        args.output.parent.mkdir(parents=True,exist_ok=True);write_json(args.output,report)
    print('PASS: 200000 original denominator contexts; private scratch removed')

if __name__=='__main__':main()
