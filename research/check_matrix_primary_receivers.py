#!/usr/bin/env python3
"""Qualify actual dynamic-matrix primary destination callbacks, not a no-op cohort."""
import argparse,json,importlib.metadata,subprocess,sys
from pathlib import Path
from dsp_lab.workspace import audio_workspace
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract
from extract_matrix_word_resources import resource
from extract_primary_control_receivers import recover

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('firmware','original-source','original-build','output'):p.add_argument('--'+name,type=Path,required=True)
    p.add_argument('--original-only',action='store_true');p.add_argument('--live-context',type=Path,action='append',default=[]);a=p.parse_args();root=Path(__file__).resolve().parents[1]
    if a.output.exists():raise ValueError('Use a fresh private receipt')
    sys.path.insert(0,str(root/'comparison'))
    from reference_diagnostics import check_reference_log
    _,_,memory,origin=extract(a.firmware.read_bytes());primary,metadata=recover(memory)
    report=dict(**origin,scope='Actual C79/37B dynamic matrix -> primary destination receiver callbacks and canonical physical side effects; no complete renderer or other destination-family claim',baseline_tree='c22a8e7bd8025452d7617d65452d92cc831241fc',seed=590059,checks=[],dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
    owned=('include/virion/ti2_matrix_primary_receivers.hpp','comparison/reference/matrix_primary_receivers_check.cpp','research/check_matrix_primary_receivers.py','comparison/reference/primary_saw_source_check.cpp','include/virion/ti2_matrix_word_source.hpp','include/virion/ti2_primary_control_receivers.hpp','include/virion/ti2_primary_control_frontend.hpp','tests/ti2_matrix_primary_receivers_test.cpp')
    report['source_sha256']={name:sha256(root/name) for name in owned}
    def run(name,command,original=False):
        result=subprocess.run([str(x) for x in command],capture_output=True,text=True,timeout=240)
        report['checks'].append(dict(name=name,exit=result.returncode,stdout=result.stdout,stderr=result.stderr,command=[str(x) for x in command]))
        if '-o' in command:
            binary=Path(command[command.index('-o')+1]);report['checks'][-1]['binary_sha256']=sha256(binary) if binary.is_file() else None
        print(name,result.returncode,flush=True)
        if result.returncode:raise RuntimeError(name)
        if original:
            log=w/(name+'.log');log.write_text(result.stdout+result.stderr)
            diagnostics=check_reference_log(log)
            notices=[line.strip() for line in result.stdout.splitlines() if 'mmu' in line.lower() or 'fallback' in line.lower()]
            if notices!=['MemoryBuffer@213: MMU based DSP memory setup successful'] or result.stderr:raise RuntimeError('Unqualified original mapping/diagnostics')
            diagnostics['mmu_mappings']=1;report['checks'][-1]['diagnostics']=diagnostics
    try:
        with audio_workspace() as w:
            seed=w/'seed';matrix=w/'matrix.bin';pr=w/'primary.bin';meta=w/'metadata.bin'
            matrix.write_bytes(resource(memory));pr.write_bytes(primary);meta.write_bytes(metadata)
            with seed.open('w') as f:
                for area,label in enumerate(('P','X','Y')):
                    for at,value in memory[label].items():f.write(f'{area:x} {at:x} {value:x}\n')
                for at,value in memory['EXTERNAL'].items():f.write(f'0 {at:x} {value:x}\n')
            report['private_resources_sha256']={x.name:sha256(x) for x in (matrix,pr,meta)}
            live=w/'live-contexts.txt';contexts=[]
            report['live_context_sha256']={}
            signed=lambda v:v-0x1000000 if v&0x800000 else v
            for file in a.live_context:
                data=json.loads(file.read_text());assert data['firmware_sha256']==origin['firmware_sha256']
                assert data['diagnostics']['mmu_mappings']==2 and data['diagnostics']['emulator_faults']==0
                report['live_context_sha256'][str(file)]=sha256(file)
                for snapshot in data['snapshots']:
                    for core in snapshot['cores']:contexts.append([signed(v) for v in core['negative_note_x48390']+core['note_x48490']])
            live.write_text(str(len(contexts))+'\n'+'\n'.join(' '.join(map(str,row)) for row in contexts)+'\n')
            cpu=a.original_source/'source/cpu/dsp56300/source';lib=a.original_build/'dsp'
            libraries=[lib/'dsp56kEmu/libdsp56kEmu.a',lib/'dsp56kBase/libdsp56kBase.a',lib/'asmjit/libasmjit.a']
            report['libraries_sha256']={str(x.relative_to(a.original_build)):sha256(x) for x in libraries}
            flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            for mode,extra in [('o2',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
                binary=w/('original-'+mode)
                run(mode+'-original-build',['c++',*flags,*extra,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/matrix_primary_receivers_check.cpp',*libraries,'-lpthread','-o',binary])
                run(mode+'-original-test',[binary,seed,matrix,pr,meta],original=True)
                if contexts:run(mode+'-live-context-matrix-test',[binary,seed,matrix,pr,meta,live],original=True)
                continued=w/('continued-'+mode)
                run(mode+'-continued-build',['c++',*flags,*extra,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/primary_saw_source_check.cpp',*libraries,'-lpthread','-o',continued])
                if mode=='o2':
                    run('preserved-default-source',[continued,seed],original=True)
                    run('preserved-coupled-pitch-source',[continued,seed,pr,meta,'--coupled-pitch'],original=True)
                run(mode+'-continued-matrix-source',[continued,seed,pr,meta,'--matrix-primary',matrix],original=True)
                if not a.original_only:
                    for stem in ('ti2_matrix_primary_receivers','ti2_matrix_word_source','ti2_primary_control_receivers','ti2_source_owner'):
                        binary=w/(stem+'-'+mode)
                        run(stem+'-'+mode+'-build',['c++',*flags,*extra,root/'tests'/(stem+'_test.cpp'),root/'tests/allocation_probe.cpp','-o',binary])
                        run(stem+'-'+mode+'-test',[binary])
    finally:
        report['source_stable']=report['source_sha256']=={name:sha256(root/name) for name in owned}
        report['scratch_removed']=not w.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
    if not report['source_stable']:raise RuntimeError('Source changed during qualification')
if __name__=='__main__':main()
