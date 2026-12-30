#!/usr/bin/env python3
"""Qualify original coupled internal oscillator live frontend and persistent vectors."""
import argparse
import importlib.metadata
import json
from pathlib import Path
import subprocess
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256,write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract
from extract_noise_color import recover as noise_resources

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for key in ('firmware','original-source','original-build','output'):p.add_argument('--'+key,type=Path,required=True)
 p.add_argument('--skip-native',action='store_true',help='Run only original comparison cohorts')
 p.add_argument('--sanitize-original',action='store_true',help='Also instrument the native semantic code in original comparison drivers')
 p.add_argument('--noise-fm',action='store_true',help='Qualify the internal-noise FM frontend, shared colored-noise preparation and continued vectors')
 a=p.parse_args();root=Path(__file__).resolve().parents[1]
 if a.output.exists():raise ValueError('Use a fresh output receipt')
 _,_,memory,provenance=extract(a.firmware.read_bytes())
 files=[root/name for name in ('include/virion/ti2_primary_coupled_loop.hpp','include/virion/ti2_primary_saw_loop.hpp','include/virion/ti2_primary_control_frontend.hpp','include/virion/ti2_primary_word_ingress.hpp','include/virion/ti2_primary_control_source.hpp','tests/ti2_primary_coupled_source_test.cpp','tests/ti2_primary_coupled_word_test.cpp','tests/ti2_primary_saw_source_test.cpp','tests/ti2_primary_saw_word_test.cpp','comparison/reference/primary_coupled_source_check.cpp','comparison/reference/primary_coupled_word_check.cpp','comparison/reference/primary_saw_word_check.cpp','research/check_primary_coupled_source.py')]
 if a.noise_fm:files += [root/name for name in ('include/virion/ti2_noise_color.hpp','include/virion/ti2_shared_noise_owner.hpp','research/extract_noise_color.py')]
 report=dict(**provenance,dsp_lab_install=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')),scope='Original P72F/P566C6 ordinary primary control frontend continued through P430 coupled vectors; no full Single audio',runs=[],source_sha256={str(x.relative_to(root)):sha256(x) for x in files})
 report['noise_fm']=a.noise_fm
 def run(cmd):
  result=subprocess.run([str(x) for x in cmd],cwd=root,capture_output=True,text=True,timeout=180)
  report['runs'].append(dict(command=[str(x) for x in cmd],exit=result.returncode,stdout=result.stdout,stderr=result.stderr))
  print(result.returncode,result.stdout[-2000:],result.stderr[-2000:],flush=True)
  if result.returncode:raise RuntimeError('Primary control frontend checker failed')
  return result
 try:
  with audio_workspace() as scratch:
   if a.noise_fm:(scratch/'noise.bin').write_bytes(noise_resources(memory)[0])
   seed=scratch/'seed'
   with seed.open('w') as f:
    for index,name in enumerate(('P','X','Y')):
     for at,value in memory[name].items():f.write(f'{index:x} {at:x} {value:x}\n')
    for at,value in memory['EXTERNAL'].items():f.write(f'0 {at:x} {value:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';b=a.original_build;binary=scratch/'original'
   nativeFlags=['c++','-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   for name,mode in ([] if a.skip_native else [('native',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]):
    native=scratch/name
    for test in ('ti2_primary_coupled_source_test.cpp','ti2_primary_coupled_word_test.cpp','ti2_primary_saw_source_test.cpp','ti2_primary_saw_word_test.cpp','ti2_primary_control_frontend_test.cpp','ti2_primary_word_ingress_test.cpp'):
     run([*nativeFlags,*mode,root/'tests'/test,root/'tests/allocation_probe.cpp','-o',native]);run([native])
   cmd=['c++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/primary_coupled_source_check.cpp',b/'dsp/dsp56kEmu/libdsp56kEmu.a',b/'dsp/dsp56kBase/libdsp56kBase.a',b/'dsp/asmjit/libasmjit.a','-lpthread','-o',binary]
   checkers=('primary_coupled_source_check.cpp','primary_coupled_word_check.cpp') if a.noise_fm else ('primary_coupled_source_check.cpp','primary_coupled_word_check.cpp','primary_saw_source_check.cpp','primary_saw_word_check.cpp')
   for checker in checkers:
    actual=[root/'comparison/reference'/checker if str(v)==str(root/'comparison/reference/primary_coupled_source_check.cpp') else v for v in cmd]
    for mode in ('o2','ubsan') if a.sanitize_original and checker.startswith('primary_coupled_') else ('o2',):
     build=actual if mode=='o2' else [*['-O1' if v=='-O2' else v for v in actual],'-fsanitize=undefined','-fno-sanitize-recover=all']
     arguments=['--noise-fm',*([scratch/'noise.bin'] if checker=='primary_coupled_source_check.cpp' else [])] if a.noise_fm else []
     run(build);report.setdefault('binary_sha256',{})[checker+'-'+mode]=sha256(binary);result=run([binary,seed,*arguments]);mapping=result.stdout.count('MMU based DSP memory setup successful')
     if mapping!=1 or result.stderr:raise RuntimeError('Original MMU/fault gate failed')
 finally:
  report['scratch_removed']=not scratch.exists();report['source_stable']=report['source_sha256']=={str(x.relative_to(root)):sha256(x) for x in files};write_json(a.output,report)
 if not report['source_stable']:raise RuntimeError('Source changed during qualification')
if __name__=='__main__':main()
