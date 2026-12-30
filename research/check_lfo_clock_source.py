#!/usr/bin/env python3
"""Exact original clocked/shared-descriptor deterministic LFO audio qualification."""
import argparse,subprocess,importlib.metadata,json
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract
from extract_lfo_control import recover

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    for name in ('firmware','original-source','original-build','output'):ap.add_argument('--'+name,type=Path,required=True)
    a=ap.parse_args();root=Path(__file__).resolve().parents[1]
    _,_,memory,origin=extract(a.firmware.read_bytes())
    report=dict(**origin,scope='Original deterministic clock/shared source, countdown, positive shared/clock initialization, P4F701 owner caches, continued receiver/init/global/physical source state; not saw/random/custom callbacks or complete renderer',source_sha256=sha256(root/'comparison/reference/lfo_clock_source_check.cpp'),driver_sha256=sha256(Path(__file__)),dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')),checks=[])
    report['headers_sha256']={name:sha256(root/'include/virion'/name) for name in ('ti2_lfo_clock_source.hpp','ti2_lfo_clock_owner.hpp','ti2_lfo_word_source.hpp','ti2_source_owner.hpp','ti2_lfo_control_owner.hpp')}
    report['native_test_sha256']=sha256(root/'tests/ti2_lfo_clock_owner_test.cpp')
    def run(name,command):
        result=subprocess.run([str(x) for x in command],capture_output=True,text=True,timeout=180)
        report['checks'].append(dict(name=name,command=[str(x) for x in command],exit=result.returncode,stdout=result.stdout,stderr=result.stderr))
        if '-o' in command:
            binary=Path(command[command.index('-o')+1])
            if binary.is_file():report['checks'][-1]['binary_sha256']=sha256(binary)
        print(name,result.returncode,flush=True)
        if result.returncode:raise RuntimeError(name+': '+result.stderr)
        return result
    try:
        with audio_workspace() as scratch:
            control,metadata=recover(memory)
            (scratch/'control.bin').write_bytes(control);(scratch/'metadata.bin').write_bytes(metadata)
            report['resources_sha256']={name:sha256(scratch/name) for name in ('control.bin','metadata.bin')}
            seed=scratch/'seed'
            with seed.open('w') as f:
                for area,label in enumerate(('P','X','Y')):
                    for address,value in memory[label].items():f.write(f'{area:x} {address:x} {value:x}\n')
                for address,value in memory['EXTERNAL'].items():f.write(f'0 {address:x} {value:x}\n')
            flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            for name,extra in [('native',['-O2']),('native-ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
                binary=scratch/name
                run(name+'-build',['c++',*flags,*extra,root/'tests/ti2_lfo_clock_owner_test.cpp',root/'tests/allocation_probe.cpp','-o',binary])
                run(name+'-test',[binary])
                for legacy in ('ti2_lfo_word_source_test','ti2_source_owner_test'):
                    binary=scratch/(name+'-'+legacy)
                    run(name+'-'+legacy+'-build',['c++',*flags,*extra,root/'tests'/(legacy+'.cpp'),root/'tests/allocation_probe.cpp','-o',binary])
                    run(name+'-'+legacy+'-test',[binary])
            source=a.original_source/'source/cpu/dsp56300/source';lib=a.original_build/'dsp'
            report['original_libraries_sha256']={str(p.relative_to(a.original_build)):sha256(p) for p in (lib/'dsp56kEmu/libdsp56kEmu.a',lib/'dsp56kBase/libdsp56kBase.a',lib/'asmjit/libasmjit.a')}
            for name,extra in [('original',['-O2']),('original-ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
                original=scratch/name
                run(name+'-build',['c++',*flags,*extra,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',source,'-isystem',source/'asmjit/src',root/'comparison/reference/lfo_clock_source_check.cpp',lib/'dsp56kEmu/libdsp56kEmu.a',lib/'dsp56kBase/libdsp56kBase.a',lib/'asmjit/libasmjit.a','-lpthread','-o',original])
                result=run(name+'-test',[original,seed,scratch/'control.bin',scratch/'metadata.bin'])
                if result.stdout.count('MMU based DSP memory setup successful')!=1 or result.stderr:raise RuntimeError('Unqualified original MMU/diagnostics: '+result.stdout+result.stderr)
    finally:
        report['scratch_removed']=not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
