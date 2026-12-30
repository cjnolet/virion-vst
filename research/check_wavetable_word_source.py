#!/usr/bin/env python3
"""Qualify exact cached Wavetable source nodes and canonical descriptor/scratch state.

Uses owned private firmware, decoded waves and original interpreter libraries.
This is a component contract, not automatic Single-mode or whole-preset audio.
"""
import argparse
import importlib.metadata
import json
import os
from pathlib import Path
import subprocess
import sys
from dsp_lab.cpp import get_include
from dsp_lab.firmware import sign_extend
from dsp_lab.provenance import sha256,write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract
from extract_wavetable_word_source import recover

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for key in ('firmware','original-source','original-build','waves','output'):
        p.add_argument('--'+key,type=Path,required=True)
    p.add_argument('--contexts',type=Path,help='Private capture directory from capture_wavetable_word_source_context.py')
    p.add_argument('--development-include',type=Path,help='Explicit temporary shared-source include override; prevents a published-pin qualification claim')
    a=p.parse_args();root=Path(__file__).resolve().parents[1]
    if a.output.exists():raise ValueError('Use a fresh output receipt')
    a.output.parent.mkdir(parents=True,exist_ok=True)
    sys.path.insert(0,str(root/'comparison'))
    from reference_diagnostics import check_reference_log
    files=[root/path for path in ('include/virion/ti2_wavetable_word_source.hpp','include/virion/ti2_advanced_control_descriptors.hpp','include/virion/ti2_wavetable_phase.hpp','include/virion/ti2_waves.hpp','include/virion/ti2_oscillators.hpp','comparison/reference/wavetable_word_source_check.cpp','tests/ti2_control_wavetable_source_test.cpp','research/check_wavetable_word_source.py','research/extract_wavetable_word_source.py')]
    _,_,memory,origin=extract(a.firmware.read_bytes())
    data,recipe=recover(memory)
    includes=[Path(get_include())]
    if a.development_include:includes.insert(0,a.development_include.resolve())
    report=dict(**origin,scope='Original cached model2 Wavetable phase/audio/producer/constructor/shared-scratch and advanced descriptor components; no complete preset or automatic allocation/scheduling claim',
                pending_published_divider_qualification=bool(a.development_include),
                dsp_lab_install=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')),
                include_paths=list(map(str,includes)),private_wave_resource_sha256=sha256(a.waves),resource_recipe=recipe,
                source_sha256={str(x.relative_to(root)):sha256(x) for x in files},runs=[])
    report['division_header_sha256']=sha256(includes[0]/'dsp_lab/runtime_division.hpp')
    def run(name,cmd,original=False):
        r=subprocess.run(list(map(str,cmd)),cwd=root,capture_output=True,text=True,timeout=240,env=env)
        item=dict(name=name,command=list(map(str,cmd)),exit=r.returncode,stdout=r.stdout,stderr=r.stderr)
        report['runs'].append(item);print(name,r.returncode,r.stdout[-1800:],r.stderr[-3000:],flush=True)
        if r.returncode:raise RuntimeError(name)
        if original:
            log=scratch/(name+'.log');log.write_text(r.stdout+r.stderr)
            item['diagnostics']=check_reference_log(log,require_mmu=False)
            notices=[line.strip() for line in r.stdout.splitlines() if 'mmu' in line.lower() or 'fallback' in line.lower()]
            if notices!=['MemoryBuffer@213: MMU based DSP memory setup successful'] or r.stderr:raise RuntimeError('Invalid original execution: '+name)
            item['diagnostics']['mmu_mappings']=1
        write_json(a.output,report)
    try:
        with audio_workspace() as scratch:
            env=dict(os.environ,TMPDIR=str(scratch));env.pop('PYTHONPATH',None)
            seed=scratch/'seed'
            with seed.open('w') as f:
                for area,name in enumerate(('P','X','Y')):
                    for at,value in memory[name].items():f.write(f'{area:x} {at:x} {value:x}\n')
                for at,value in memory['EXTERNAL'].items():f.write(f'0 {at:x} {value:x}\n')
            controls=scratch/'controls.bin';controls.write_bytes(data)
            contexts=None
            if a.contexts:
                rows=[];context_hashes={}
                for rate in (44100,48000):
                    source=a.contexts/f'context-{rate}.json';context_hashes[str(rate)]=sha256(source);capture=json.loads(source.read_text())
                    assert capture['sample_rate']==rate and len(capture['snapshots'])==6
                    for snapshot in capture['snapshots']:
                        assert len(snapshot['cores'])==2
                        for core in snapshot['cores']:
                            values=core['words'];assert len(values)==28 and values[2]==0x7fffff and values[4]==1
                            rows.append([sign_extend(x,24) for x in values[:4]])
                contexts=scratch/'contexts';contexts.write_text(''.join(' '.join(map(str,row))+'\n' for row in rows))
                report['actual_contexts']=dict(count=len(rows),sample_rates=[44100,48000],capture_sha256=context_hashes)
            cpu=a.original_source/'source/cpu/dsp56300/source';b=a.original_build/'dsp'
            flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),*['-I'+str(x) for x in includes],'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            libs=[b/'dsp56kEmu/libdsp56kEmu.a',b/'dsp56kBase/libdsp56kBase.a',b/'asmjit/libasmjit.a']
            report['original_libraries_sha256']={str(x):sha256(x) for x in libs}
            for mode,opts in [('o2',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
                original=scratch/('original-'+mode)
                run(mode+'-original-build',['c++',*flags,*opts,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/wavetable_word_source_check.cpp',*libs,'-lpthread','-o',original])
                report.setdefault('original_binary_sha256',{})[mode]=sha256(original)
                run(mode+'-original-generated',[original,seed,a.waves],original=True)
                if contexts:run(mode+'-original-actual-rate-contexts',[original,seed,a.waves,contexts],original=True)
                native=scratch/('native-'+mode)
                run(mode+'-native-build',['c++',*flags,*opts,root/'tests/ti2_control_wavetable_source_test.cpp',root/'tests/allocation_probe.cpp','-o',native])
                run(mode+'-native-synthetic',[native]);run(mode+'-native-private-resources',[native,a.waves,controls])
    finally:
        report['scratch_removed']=not scratch.exists();report['source_stable']=report['source_sha256']=={str(x.relative_to(root)):sha256(x) for x in files};write_json(a.output,report)
    if not report['source_stable']:raise RuntimeError('Source changed during qualification')
if __name__=='__main__':main()
