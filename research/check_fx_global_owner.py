#!/usr/bin/env python3
"""Qualify original global shared-pair service, random vector and FX sharing."""
import argparse,json,subprocess,importlib.metadata
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256,write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_fx_global_owner import resource

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for n in ('firmware','original-source','original-build','output'):p.add_argument('--'+n,type=Path,required=True)
 p.add_argument('--ubsan',action='store_true');p.add_argument('--live-context-directory',type=Path);a=p.parse_args();root=Path(__file__).resolve().parents[1]
 require(not a.output.exists(),'Use a fresh receipt');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
 _,_,memory,origin=extract(a.firmware.read_bytes())
 report=dict(**origin,scope='Original P53111 global pair, P59360 random vector and explicit P58EFC sharing; caller cadence and full renderer not qualified',runs=[],dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
 def run(name,cmd,original=False):
  r=subprocess.run([str(x) for x in cmd],capture_output=True,text=True,timeout=240)
  report['runs'].append(dict(name=name,exit=r.returncode,stdout=r.stdout,stderr=r.stderr,command=[str(x) for x in cmd]));print(name,r.returncode,r.stdout[-1500:],r.stderr[-3000:],flush=True)
  if r.returncode:raise RuntimeError(name)
  if original and (r.stdout.count('MMU based DSP memory setup successful')!=1 or r.stderr):raise RuntimeError('Unqualified MMU/diagnostics')
 try:
  with audio_workspace() as scratch:
   payload=scratch/'global.bin';payload.write_bytes(resource(memory));seed=scratch/'seed'
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,w in memory[name].items():f.write(f'{area:x} {at:x} {w:x}\n')
    for at,w in memory['EXTERNAL'].items():f.write(f'0 {at:x} {w:x}\n')
   contexts=[];report['live_context_sha256']={}
   if a.live_context_directory:
    for rate in (44100,48000):
     path=a.live_context_directory/f'context-{rate}.json';data=json.loads(path.read_text());report['live_context_sha256'][str(rate)]=sha256(path)
     require(data['firmware_sha256']==origin['firmware_sha256'],'Mismatched live firmware')
     for epoch in data['snapshots']:
      for core in epoch['cores']:
       convert=lambda v:v-0x1000000 if v&0x800000 else v
       contexts.append([convert(core[n]) for n in ('x54146','y4a','y4b')])
   live=scratch/'live';live.write_text('\n'.join(' '.join(map(str,row)) for row in contexts)+'\n');report['actual_context_count']=len(contexts)
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   extra=['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else ['-O2']
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp';source=root/'comparison/reference/fx_global_owner_check.cpp';binary=scratch/'original'
   report['sources_sha256']={n:sha256(root/n) for n in ('include/virion/ti2_fx_global_owner.hpp','include/virion/ti2_fx_oscillator.hpp','tests/ti2_fx_global_owner_test.cpp','comparison/reference/fx_global_owner_check.cpp','research/extract_fx_global_owner.py','research/check_fx_global_owner.py')}
   report['libraries_sha256']={str(q.relative_to(a.original_build)):sha256(q) for q in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
   report['resource_sha256']=sha256(payload)
   run('native-build',['c++',*flags,*extra,root/'tests/ti2_fx_global_owner_test.cpp',root/'tests/allocation_probe.cpp','-o',scratch/'native'])
   run('native-test',[scratch/'native',payload])
   run('original-build',['c++',*flags,*extra,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',source,libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary])
   report['binary_sha256']=sha256(binary)
   run('original-test',[binary,seed,payload,*([live] if contexts else [])],original=True)
 finally:
  report['scratch_removed']=not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
