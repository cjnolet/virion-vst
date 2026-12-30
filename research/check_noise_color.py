#!/usr/bin/env python3
"""Qualify original colored-noise controls, filtering and complete source visits."""
import argparse,importlib.metadata,json,subprocess
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from dsp_lab.firmware import sign_extend
from extract_effect_presets import extract
from extract_noise_color import recover
from extract_main_highpass import FIRMWARE_SHA256

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('firmware','original-source','original-build','rate-context','output'):
        parser.add_argument('--'+name,type=Path,required=True)
    args=parser.parse_args();root=Path(__file__).resolve().parents[1]
    _,_,memory,origin=extract(args.firmware.read_bytes())
    if origin['firmware_sha256']!=FIRMWARE_SHA256:raise ValueError('Unqualified firmware')
    rates=[];contexts={}
    for rate in (44100,48000):
        path=args.rate_context/f'context-{rate}.json';context=json.loads(path.read_text())
        if context['sample_rate']!=rate or context['firmware_sha256']!=FIRMWARE_SHA256 or context['diagnostics']['mmu_mappings']!=2 or context['diagnostics']['emulator_faults']!=0 or context['finite_audio_energy']<=0:
            raise ValueError('Unqualified original rate context')
        values={core['x484b7'] for visit in context['snapshots'] for core in visit['cores']}
        if len(values)!=1:raise ValueError('Declare distinct live rate contexts separately')
        rates.append(sign_extend(values.pop(),24));contexts[str(rate)]={'sha256':sha256(path),'snapshots':len(context['snapshots']),'mmu_mappings':2,'emulator_faults':0}
    report=dict(**origin,scope='Original complete shared/colored/white/Split/noise-FM-reuse source visits, exact coefficient/filter laws and canonical37/39 receivers; not oscillator-FM6BC or automatic renderer',
                checks=[],rate_contexts=contexts,dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
    names=('include/virion/ti2_noise_color.hpp','include/virion/ti2_noise_control_owner.hpp','include/virion/ti2_shared_noise_owner.hpp','include/virion/ti2_source_owner.hpp','research/check_noise_color.py','research/extract_noise_color.py',
           'comparison/reference/noise_color_owner_check.cpp','comparison/reference/noise_control_owner_check.cpp','tests/ti2_noise_color_test.cpp')
    report['source_sha256']={name:sha256(root/name) for name in names}
    def run(name,command,original=False):
        result=subprocess.run([str(x) for x in command],capture_output=True,text=True,timeout=240)
        record=dict(name=name,exit=result.returncode,stdout=result.stdout,stderr=result.stderr)
        if '-o' in command:
            binary=Path(command[command.index('-o')+1]);record['binary_sha256']=sha256(binary) if binary.exists() else None
        report['checks'].append(record);print(name,result.returncode,flush=True)
        if result.returncode:raise RuntimeError(name)
        if original and (result.stdout.count('MMU based DSP memory setup successful')!=1 or result.stderr or 'DSP 56300 ERROR' in result.stdout):raise RuntimeError('Unqualified original mapping or diagnostics')
    try:
        with audio_workspace() as scratch:
            internal=scratch/'internal.words';program=scratch/'program.words'
            internal.write_text(''.join(f'{memory["P"].get(i,0):06x}\n' for i in range(0x2000)))
            program.write_text(''.join(f'{memory["EXTERNAL"].get(i,0):06x}\n' for i in range(0x4f000,0x60000)))
            data,bindings=recover(memory);resource=scratch/'noise.bin';metadata=scratch/'receivers.bin';resource.write_bytes(data);metadata.write_bytes(bindings)
            report['resource_sha256']={'noise.bin':sha256(resource),'receivers.bin':sha256(metadata)}
            source=args.original_source/'source/cpu/dsp56300/source';libs=args.original_build/'dsp'
            libraries=[libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a']
            report['original_libraries_sha256']={str(p.relative_to(args.original_build)):sha256(p) for p in libraries}
            flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            for mode,extra in [('o2',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
                for stem in ('ti2_noise_color','ti2_shared_noise_owner','ti2_phase_history','ti2_source_owner'):
                    binary=scratch/(stem+'-'+mode)
                    run(stem+'-'+mode+'-build',['c++',*flags,*extra,root/'tests'/(stem+'_test.cpp'),root/'tests/allocation_probe.cpp','-o',binary])
                    run(stem+'-'+mode+'-test',[binary])
                for stem,arguments in [('noise_color_owner',[internal,program,resource,*rates]),('noise_control_owner',[internal,program,resource,metadata]),('shared_noise_owner',[internal,program])]:
                    binary=scratch/(stem+'-'+mode)
                    run(stem+'-'+mode+'-build',['c++',*flags,*extra,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',source,'-isystem',source/'asmjit/src',root/'comparison/reference'/(stem+'_check.cpp'),*libraries,'-lpthread','-o',binary])
                    run(stem+'-'+mode+'-original',[binary,*arguments],original=True)
    finally:
        report['scratch_removed']=not scratch.exists();args.output.parent.mkdir(parents=True,exist_ok=True);write_json(args.output,report)
if __name__=='__main__':main()
