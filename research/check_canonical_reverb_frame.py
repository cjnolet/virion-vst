#!/usr/bin/env python3
"""Development qualification of native delay/reverb components, with no allocator stubs."""
import argparse, subprocess, importlib.metadata, json
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('firmware','original-source','original-build','output'):p.add_argument('--'+name,type=Path,required=True)
 p.add_argument('--component',choices=('delay-ramp','reverb-ramp','delay-channel','reverb-channel','reverb-inside-channel','reverb-lattice','time','time-tail','wet','dry','negative','common-delay','common-reverb','frame-delay','frame-reverb','main-delay','offset-delay','offset-reverb'),default='delay-channel');p.add_argument('--native-only',action='store_true');p.add_argument('--force-interpreter',action='store_true');p.add_argument('--warm-frames',type=int,choices=(1,4),default=1);p.add_argument('--ubsan',action='store_true');a=p.parse_args();root=Path(__file__).resolve().parents[1];require(not a.output.exists(),'fresh receipt required');require(sha256(a.firmware)=='8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a','unknown firmware')
 _,_,memory,origin=extract(a.firmware.read_bytes());sources=[root/'include/virion/ti2_canonical_reverb_frame.hpp',root/'comparison/reference/canonical_reverb_frame_check.cpp',root/'tests/ti2_canonical_reverb_frame_test.cpp',root/'include/virion/ti2_canonical_eq_phaser_frame.hpp',Path(__file__)];sources=list(dict.fromkeys([*sorted((root/'include/virion').glob('*.hpp')),*sources]));before={str(x.relative_to(root)):sha256(x) for x in sources};report=dict(**origin,scope='Native delay/reverb independently retained canonical RAM and State, real mode/LA/LC/SC and explicit physical RAM coverage; concrete native5C422/51123 dependencies, original563AF/50C8F boundary coverage',sources_sha256=before,runs=[],component=a.component,ubsan=a.ubsan,warm_frames=a.warm_frames,native_only=a.native_only);scratch=None
 report['dependency_install']=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json'));report['shared_headers_sha256']={x.name:sha256(x) for x in sorted((Path(get_include())/'dsp_lab').glob('*.hpp'))}
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed'
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for address,value in memory[name].items():f.write(f'{area:x} {address:x} {value:x}\n')
    for address,value in memory['EXTERNAL'].items():f.write(f'0 {address:x} {value:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp';libraries=[libs/x for x in ('dsp56kEmu/libdsp56kEmu.a','dsp56kBase/libdsp56kBase.a','asmjit/libasmjit.a')];report['libraries_sha256']={str(x.relative_to(a.original_build)):sha256(x) for x in libraries};flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem',str(cpu),'-isystem',str(cpu/'asmjit/src'),'-DREVERB_WARM_FRAMES='+str(a.warm_frames),'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC'];flags+=['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else ['-O2']
   if a.force_interpreter:
    evidence=a.original_build/'provenance.json';require(evidence.is_file(),'fresh interpreter provenance required');proof=json.loads(evidence.read_text());require(proof.get('source_stable') and 'g_useJIT=false' in proof.get('mode_probe',{}).get('stdout',''),'matching FORCE_INTERPRETER proof required');require(all(proof['libraries_sha256'].get(str(x.relative_to(a.original_build)))==sha256(x) for x in libraries),'interpreter archive hash mismatch');report['reference_provenance_sha256']=sha256(evidence);flags+=['-DDSP56K_FORCE_INTERPRETER']
   report['force_interpreter']=a.force_interpreter
   if a.native_only:
    flags+=['-fstack-protector-strong','-U_FORTIFY_SOURCE','-D_FORTIFY_SOURCE=2']
    if a.ubsan:flags+=['-fsanitize=address']
    commands=[('build',['c++',*flags,root/'tests/ti2_canonical_reverb_frame_test.cpp',root/'tests/allocation_probe.cpp','-o',scratch/'native']),('native',[scratch/'native'])]
   else:commands=[('build',['c++',*flags,root/'comparison/reference/canonical_reverb_frame_check.cpp',*libraries,'-lpthread','-o',scratch/'reference']),('reference',[scratch/'reference',seed,a.component])]
   for name,cmd in commands:
    run=subprocess.run(list(map(str,cmd)),capture_output=True,text=True,timeout=600);report['runs'].append(dict(name=name,command=list(map(str,cmd)),exit=run.returncode,stdout=run.stdout,stderr=run.stderr));print(name,run.returncode,run.stdout[-3000:],run.stderr[-3000:],flush=True);require(run.returncode==0 and not run.stderr,name+' failed')
    if name=='build':report['compiled_probe_sha256']=sha256(Path(cmd[-1]))
    if name=='reference':require(run.stdout.count('MMU based DSP memory setup successful')==1 and all(line.startswith(('MemoryBuffer@213: MMU based DSP memory setup successful','Jit@154: No profiler detected','PASS native reverb/delay')) for line in run.stdout.splitlines()),'unexpected reference diagnostics')
   report['source_stable']=before=={str(x.relative_to(root)):sha256(x) for x in sources};require(report['source_stable'],'source changed')
 finally:
  report['scratch_removed']=scratch is None or not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
