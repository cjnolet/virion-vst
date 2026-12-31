#!/usr/bin/env python3
"""Qualification of native FX bodies with actual copied-code return context."""
import argparse, subprocess, json, importlib.metadata
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('firmware','original-source','original-build','output'):p.add_argument('--'+name,type=Path,required=True)
 p.add_argument('--component',choices=('linked-delay','linked-reverb','both'),default='linked-delay');p.add_argument('--native-only',action='store_true');p.add_argument('--warm-frames',type=int,choices=(1,4),default=1);p.add_argument('--ubsan',action='store_true');a=p.parse_args();root=Path(__file__).resolve().parents[1];require(not a.output.exists(),'fresh receipt required');require(sha256(a.firmware)=='8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a','unknown firmware')
 _,_,memory,origin=extract(a.firmware.read_bytes());sources=[root/'include/virion/ti2_canonical_threaded_fx_graph.hpp',root/'comparison/reference/canonical_relocated_fx_graph_check.cpp',root/'tests/ti2_canonical_threaded_fx_graph_test.cpp',root/'include/virion/ti2_canonical_eq_phaser_frame.hpp',Path(__file__),root/'requirements-dsp-lab.txt',*sorted((root/'include/virion').glob('*.hpp'))];before={str(x.relative_to(root)):sha256(x) for x in sources};report=dict(**origin,scope='Copied-code native5634A/56373/5638E/563AF/563C6 threadedgraph, authored authentic on-chip/external body copies and actual callback SSH witnesses, actualentrySSH/LA/mode, independent native allocatedlayout retainedwarm plus lowinternal first-frame CPUfixtures, no wholepreset/host/hardwareclaim',sources_sha256=before,runs=[],component=a.component,ubsan=a.ubsan,warm_frames=a.warm_frames,native_only=a.native_only,shared_headers_sha256={str(x.relative_to(get_include())):sha256(x) for x in sorted(get_include().rglob('*')) if x.is_file()});scratch=None
 report['dependency_install']=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json'))
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed'
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for address,value in memory[name].items():f.write(f'{area:x} {address:x} {value:x}\n')
    for address,value in memory['EXTERNAL'].items():f.write(f'0 {address:x} {value:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp';libraries=[libs/x for x in ('dsp56kEmu/libdsp56kEmu.a','dsp56kBase/libdsp56kBase.a','asmjit/libasmjit.a')];report['libraries_sha256']={str(x.relative_to(a.original_build)):sha256(x) for x in libraries};backend_provenance=a.original_build/'provenance.json';backend=json.loads(backend_provenance.read_text());require(backend['source_stable'] and backend['mode_probe']['stdout']=='MemoryBuffer@213: MMU based DSP memory setup successful\nJit@154: No profiler detected\nPASS g_useJIT=false FORCE_INTERPRETER DSP56300_DEBUGGER=1 innerDO_retired=5 onExec=5\n' and backend['libraries_sha256']==report['libraries_sha256'],'unqualified original backend');require(all((cpu/name).is_file() and sha256(cpu/name)==wanted for name,wanted in backend['source_sha256'].items()),'original source/header mismatch');report['backend_provenance_sha256']=sha256(backend_provenance);flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem',str(cpu),'-isystem',str(cpu/'asmjit/src'),'-DREVERB_WARM_FRAMES='+str(a.warm_frames),'-DDSP56K_FORCE_INTERPRETER','-DDSP56300_DEBUGGER=1','-DASMJIT_STATIC'];flags+=['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else ['-O2']
   if a.native_only:
    flags+=['-fstack-protector-strong','-U_FORTIFY_SOURCE','-D_FORTIFY_SOURCE=2']
    if a.ubsan:flags+=['-fsanitize=address']
    commands=[('build',['c++',*flags,root/'tests/ti2_canonical_threaded_fx_graph_test.cpp',root/'tests/allocation_probe.cpp','-o',scratch/'native']),('native',[scratch/'native'])]
   else:commands=[('build',['c++',*flags,root/'comparison/reference/canonical_relocated_fx_graph_check.cpp',*libraries,'-lpthread','-o',scratch/'reference'])]+[(('reference-'+component) if a.component=='both' else 'reference',[scratch/'reference',seed,component]) for component in (('linked-delay','linked-reverb') if a.component=='both' else (a.component,))]
   for name,cmd in commands:
    run=subprocess.run(list(map(str,cmd)),capture_output=True,text=True,timeout=600);report['runs'].append(dict(name=name,command=list(map(str,cmd)),exit=run.returncode,stdout=run.stdout,stderr=run.stderr));print(name,run.returncode,run.stdout[-3000:],run.stderr[-3000:],flush=True);require(run.returncode==0 and not run.stderr,name+' failed')
    if name=='build':report['compiled_binary_sha256']=sha256(scratch/('native' if a.native_only else 'reference'))
    if name.startswith('reference'):require(run.stdout.count('MMU based DSP memory setup successful')==1 and all(line.startswith(('MemoryBuffer@213: MMU based DSP memory setup successful','Jit@154: No profiler detected','PASS native relocated threaded FX')) for line in run.stdout.splitlines()),'unexpected reference diagnostics')
   report['source_stable']=before=={str(x.relative_to(root)):sha256(x) for x in sources};require(report['source_stable'],'source changed')
 finally:
  report['scratch_removed']=scratch is None or not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
