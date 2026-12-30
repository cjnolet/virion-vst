#!/usr/bin/env python3
"""Compare the original shared noise feedback core and actual white-noise mix."""
import argparse,importlib.metadata,json,subprocess
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('firmware','original-source','original-build','output'):parser.add_argument('--'+name,type=Path,required=True)
    args=parser.parse_args();root=Path(__file__).resolve().parents[1]
    _,_,memory,origin=extract(args.firmware.read_bytes())
    report=dict(**origin,scope='Original shared phase/64-cell-clear/feedback core and white-color source mix; not colored-noise processing or complete renderer',checks=[],
                dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
    report['source_sha256']={name:sha256(root/name) for name in ('include/virion/ti2_shared_noise_owner.hpp','comparison/reference/shared_noise_owner_check.cpp','tests/ti2_shared_noise_owner_test.cpp','research/check_shared_noise_owner.py')}
    def run(name,command,original=False):
        result=subprocess.run([str(x) for x in command],capture_output=True,text=True,timeout=240)
        report['checks'].append(dict(name=name,exit=result.returncode,stdout=result.stdout,stderr=result.stderr))
        if '-o' in command:
            binary=Path(command[command.index('-o')+1]);report['checks'][-1]['binary_sha256']=sha256(binary) if binary.exists() else None
        print(name,result.returncode,flush=True)
        if result.returncode:raise RuntimeError(name)
        if original and (result.stdout.count('MMU based DSP memory setup successful')!=1 or result.stderr):raise RuntimeError('Unqualified mapping or original diagnostics')
    try:
        with audio_workspace() as scratch:
            internal=scratch/'internal.words';program=scratch/'program.words'
            internal.write_text(''.join(f'{memory["P"].get(i,0):06x}\n' for i in range(0x2000)))
            program.write_text(''.join(f'{memory["EXTERNAL"].get(i,0):06x}\n' for i in range(0x4f000,0x60000)))
            flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            source=args.original_source/'source/cpu/dsp56300/source';libs=args.original_build/'dsp'
            libraries=[libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a']
            report['libraries_sha256']={str(p.relative_to(args.original_build)):sha256(p) for p in libraries}
            for mode,extra in [('o2',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
                native=scratch/('native-'+mode)
                run(mode+'-native-build',['c++',*flags,*extra,root/'tests/ti2_shared_noise_owner_test.cpp',root/'tests/allocation_probe.cpp','-o',native])
                run(mode+'-native-test',[native])
                original=scratch/('original-'+mode)
                run(mode+'-original-build',['c++',*flags,*extra,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',source,'-isystem',source/'asmjit/src',root/'comparison/reference/shared_noise_owner_check.cpp',*libraries,'-lpthread','-o',original])
                run(mode+'-original-test',[original,internal,program],original=True)
    finally:
        report['scratch_removed']=not scratch.exists();args.output.parent.mkdir(parents=True,exist_ok=True);write_json(args.output,report)
if __name__=='__main__':main()
