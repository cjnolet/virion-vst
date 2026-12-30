#!/usr/bin/env python3
"""Qualify original 4..512-word partitions, voice gain, split source and rings."""
import argparse,json,subprocess,importlib.metadata
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('firmware','original-source','original-build','output'):
        parser.add_argument('--'+name,type=Path,required=True)
    args=parser.parse_args();root=Path(__file__).resolve().parents[1]
    _,_,memory,origin=extract(args.firmware.read_bytes())
    report=dict(**origin,scope='Original partition, gain, split-source and ring arithmetic; native Engine collection/copy; no automatic graph or hardware claim',checks=[],
                dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
    headers=('ti2_voice_vector_context.hpp','ti2_voice_gain.hpp','ti2_voice_two_pass.hpp','ti2_insert_bus.hpp','ti2_split_filter_words.hpp','ti2_filter_routing_words.hpp','ti2_engine_word_bus.hpp','engine.hpp')
    report['headers_sha256']={name:sha256(root/'include/virion'/name) for name in headers}
    report['driver_sha256']=sha256(Path(__file__))
    def run(name,command,original=False):
        result=subprocess.run([str(x) for x in command],capture_output=True,text=True,timeout=240)
        report['checks'].append(dict(name=name,exit=result.returncode,stdout=result.stdout,stderr=result.stderr))
        if '-o' in command:
            binary=Path(command[command.index('-o')+1]);report['checks'][-1]['binary_sha256']=sha256(binary) if binary.exists() else None
        print(name,result.returncode,flush=True)
        if result.returncode:raise RuntimeError(name)
        if original and (result.stdout.count('MMU based DSP memory setup successful')!=1 or result.stderr):
            raise RuntimeError('Unqualified original mapping or diagnostics')
    try:
        with audio_workspace() as scratch:
            internal=scratch/'internal.words';program=scratch/'program.words'
            internal.write_text(''.join(f'{memory["P"].get(i,0):06x}\n' for i in range(0x2000)))
            program.write_text(''.join(f'{memory["EXTERNAL"].get(i,0):06x}\n' for i in range(0x4f000,0x60000)))
            signed=lambda v:v-0x1000000 if v&0x800000 else v
            controls=scratch/'routing-controls.txt'
            values=[signed(memory['EXTERNAL'][0x48486+i]) for i in range(9)]
            values += [signed(memory[area][address]) for start in (0xb3a,0xb3d,0xb40)
                       for address in range(start,start+3) for area in ('X','Y')]
            controls.write_text('\n'.join(map(str,values))+'\n')
            flags=['-std=c++17' ,'-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            source=args.original_source/'source/cpu/dsp56300/source';libs=args.original_build/'dsp'
            libraries=[libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a']
            report['libraries_sha256']={str(p.relative_to(args.original_build)):sha256(p) for p in libraries}
            for mode,extra in [('o2',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
                for stem in ('voice_vector_context','insert_bus','voice_two_pass','filter_routing_words'):
                    cpp=root/'comparison/reference'/(stem+'_check.cpp');binary=scratch/(stem+'-'+mode)
                    report.setdefault('oracles_sha256',{})[stem]=sha256(cpp)
                    run(stem+'-'+mode+'-build',['c++',*flags,*extra,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',source,'-isystem',source/'asmjit/src',cpp,*libraries,'-lpthread','-o',binary])
                    for cohort,options in [('legacy',[]),('large',['--large-vectors'])]:
                        run(stem+'-'+mode+'-'+cohort,[binary,internal,program,*([controls] if stem=='filter_routing_words' else []),*options],original=True)
                for stem in ('ti2_voice_vector_context','ti2_insert_bus','ti2_voice_gain','ti2_voice_two_pass','ti2_filter_routing_words','ti2_engine_word_bus','ti2_word_output','ti2_analog_boost_word'):
                    cpp=root/'tests'/(stem+'_test.cpp');binary=scratch/(stem+'-'+mode)
                    report.setdefault('native_sources_sha256',{})[stem]=sha256(cpp)
                    run(stem+'-'+mode+'-build',['c++',*flags,*extra,cpp,root/'tests/allocation_probe.cpp','-o',binary])
                    run(stem+'-'+mode+'-test',[binary])
    finally:
        report['scratch_removed']=not scratch.exists();args.output.parent.mkdir(parents=True,exist_ok=True);write_json(args.output,report)
if __name__=='__main__':main()
