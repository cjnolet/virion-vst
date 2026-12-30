#!/usr/bin/env python3
"""Qualify the original ordinary part/envelope and external working-storage owners."""
import argparse,subprocess,importlib.metadata,json
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract
from extract_part_control import recover

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    for name in ('firmware','original-source','original-build','output'):ap.add_argument('--'+name,type=Path,required=True)
    a=ap.parse_args();root=Path(__file__).resolve().parents[1]
    _,_,memory,origin=extract(a.firmware.read_bytes());resource,expanded,metadata=recover(memory)
    report=dict(**origin,scope='Original20envelope receiver laws, shared descriptor/physical sustain ownership, expanded alias/template and physical packing; not full512receiver/audio integration',source_sha256=sha256(root/'comparison/reference/part_control_owner_check.cpp'),header_sha256=sha256(root/'include/virion/ti2_part_control_owner.hpp'),driver_sha256=sha256(Path(__file__)),extractor_sha256=sha256(root/'research/extract_part_control.py'),dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')),checks=[])
    def run(name,command):
        result=subprocess.run([str(x) for x in command],capture_output=True,text=True,timeout=180)
        record=dict(name=name,command=[str(x) for x in command],exit=result.returncode,stdout=result.stdout,stderr=result.stderr)
        if '-o' in command:
            binary=Path(command[command.index('-o')+1])
            if binary.is_file():record['binary_sha256']=sha256(binary)
        elif name.endswith('-test') and Path(command[0]).is_file():record['binary_sha256']=sha256(Path(command[0]))
        report['checks'].append(record);print(name,result.returncode,flush=True)
        if result.returncode:raise RuntimeError(name)
        return result
    try:
        with audio_workspace() as scratch:
            for name,payload in [('part.bin',resource),('expanded.bin',expanded),('receivers.bin',metadata)]:(scratch/name).write_bytes(payload)
            seed=scratch/'seed'
            with seed.open('w') as f:
                for area,label in enumerate(('P','X','Y')):
                    for address,value in memory[label].items():f.write(f'{area:x} {address:x} {value:x}\n')
                for address,value in memory['EXTERNAL'].items():f.write(f'0 {address:x} {value:x}\n')
            report['resources_sha256']={n:sha256(scratch/n) for n in ('part.bin','expanded.bin','receivers.bin')}
            flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            for name,extra in [('native',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
                binary=scratch/name;run(name+'-build',['c++',*flags,*extra,root/'tests/ti2_part_control_owner_test.cpp',root/'tests/allocation_probe.cpp','-o',binary]);run(name+'-test',[binary])
            source=a.original_source/'source/cpu/dsp56300/source';lib=a.original_build/'dsp'
            report['original_libraries_sha256']={str(p.relative_to(a.original_build)):sha256(p) for p in (lib/'dsp56kEmu/libdsp56kEmu.a',lib/'dsp56kBase/libdsp56kBase.a',lib/'asmjit/libasmjit.a')}
            original=scratch/'original'
            run('original-build',['c++',*flags,'-O2','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',source,'-isystem',source/'asmjit/src',root/'comparison/reference/part_control_owner_check.cpp',lib/'dsp56kEmu/libdsp56kEmu.a',lib/'dsp56kBase/libdsp56kBase.a',lib/'asmjit/libasmjit.a','-lpthread','-o',original])
            result=run('original-test',[original,seed,scratch/'part.bin',scratch/'receivers.bin',scratch/'expanded.bin'])
            report['mmu_mappings']=result.stdout.count('MMU based DSP memory setup successful')
            if report['mmu_mappings']!=1 or result.stderr:raise RuntimeError('Unqualified original MMU/diagnostics')
    finally:
        report['scratch_removed']=not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
