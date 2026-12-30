#!/usr/bin/env python3
"""Exact original HyperSaw nodes; scalar words only, private resources transient."""
import argparse,importlib.metadata,json,subprocess
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_hypersaw_word_source import resource

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for n in ('firmware','original-source','original-build','output'):p.add_argument('--'+n,type=Path,required=True)
 p.add_argument('--ubsan',action='store_true');p.add_argument('--development-dsp-lab-include',type=Path);p.add_argument('--live-context-directory',type=Path);a=p.parse_args();root=Path(__file__).resolve().parents[1]
 require(not a.output.exists(),'fresh receipt required');require(sha256(a.firmware)==FIRMWARE_SHA256,'firmware mismatch')
 _,_,memory,origin=extract(a.firmware.read_bytes())
 files=['include/virion/ti2_advanced_control_descriptors.hpp','include/virion/ti2_wavetable_word_source.hpp','tests/ti2_control_hypersaw_source_test.cpp','research/extract_hypersaw_word_source.py','include/virion/ti2_hypersaw_word_source.hpp','comparison/reference/hypersaw_word_source_check.cpp','research/check_hypersaw_word_source.py']
 report=dict(**origin,scope='Literal HyperSaw source nodes; normal engine/source compiler not qualified',dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')),sources={n:sha256(root/n) for n in files},runs=[])
 def run(name,cmd,original=False):
  r=subprocess.run([str(x)for x in cmd],cwd=root,capture_output=True,text=True,timeout=240)
  report['runs'].append(dict(name=name,command=list(map(str,cmd)),exit=r.returncode,stdout=r.stdout,stderr=r.stderr));print(name,r.returncode,r.stdout[-2000:],r.stderr[-4000:],flush=True)
  if r.returncode:raise RuntimeError(name)
  if original and (r.stdout.count('MMU based DSP memory setup successful')!=1 or r.stderr):raise RuntimeError('genuine MMU/diagnostic gate')
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed'
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,w in memory[name].items():f.write(f'{area:x} {at:x} {w:x}\n')
    for at,w in memory['EXTERNAL'].items():f.write(f'0 {at:x} {w:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp'
   report['original_libraries_sha256']={str(p):sha256(p) for p in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   mode=['-O1','-fsanitize=undefined','-fno-sanitize-recover=all']if a.ubsan else ['-O2']
   if a.development_dsp_lab_include:
    flags+=['-I'+str(a.development_dsp_lab_include)];report['development_shared_divider_sha256']=sha256(a.development_dsp_lab_include/'dsp_lab/runtime_division.hpp')
   payload=scratch/'resources';payload.write_bytes(resource(memory));report['resource_sha256']=sha256(payload)
   live=[]
   if a.live_context_directory:
    for rate in (44100,48000):
     path=a.live_context_directory/f'context-{rate}.json';data=json.loads(path.read_text());report.setdefault('actual_context_sources',{})[str(rate)]=sha256(path)
     for epoch in data['snapshots']:
      for core in epoch['cores']:
       v=core['y43'];live.append(v-0x1000000 if v&0x800000 else v)
   liveFile=scratch/'live';liveFile.write_text(' '.join(map(str,live))+'\n');report['actual_y43_count']=len(live)
   native=scratch/'native'
   run('native-build',['c++',*flags,*mode,root/'tests/ti2_control_hypersaw_source_test.cpp',root/'tests/allocation_probe.cpp','-o',native]);run('native-synthetic',[native]);run('native-test',[native,payload])
   binary=scratch/'original'
   run('build',['c++',*flags,*mode,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/hypersaw_word_source_check.cpp',libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary]);report['binary_sha256']=sha256(binary)
   run('original',[binary,seed],True)
   if live:run('original-actual-y43',[binary,seed,liveFile],True)
 finally:
  report['scratch_removed']=not scratch.exists();report['sources_stable']=report['sources']=={n:sha256(root/n)for n in files};write_json(a.output,report)
if __name__=='__main__':main()
