#!/usr/bin/env python3
"""Qualify actual alternate-quality P72F/P566C6 and continued source vectors."""
import argparse
from pathlib import Path
import subprocess
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256,write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for key in ('firmware','original-source','original-build','output'):p.add_argument('--'+key,type=Path,required=True)
 a=p.parse_args();root=Path(__file__).resolve().parents[1]
 if a.output.exists():raise ValueError('Use a fresh output receipt')
 _,_,memory,provenance=extract(a.firmware.read_bytes())
 files=[root/name for name in ('include/virion/ti2_primary_control_frontend.hpp','include/virion/ti2_primary_word_ingress.hpp','include/virion/ti2_primary_control_source.hpp','include/virion/ti2_primary_coupled_loop.hpp','include/virion/ti2_classic_loop.hpp','research/check_primary_alternate.py','tests/ti2_primary_control_frontend_test.cpp','comparison/reference/primary_alternate_check.cpp')]
 report=dict(**provenance,scope='Original alternate-quality control/frontend and continued primary source vector, explicit linear source register modifiers and circular output; no full Single renderer claim',runs=[],source_sha256={str(x.relative_to(root)):sha256(x) for x in files})
 def run(cmd):
  result=subprocess.run([str(x) for x in cmd],cwd=root,capture_output=True,text=True,timeout=180)
  report['runs'].append(dict(command=[str(x) for x in cmd],exit=result.returncode,stdout=result.stdout,stderr=result.stderr))
  print(result.returncode,result.stdout[-2000:],result.stderr[-2000:],flush=True)
  if result.returncode:raise RuntimeError('Primary control frontend checker failed')
  return result
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed'
   with seed.open('w') as f:
    for index,name in enumerate(('P','X','Y')):
     for at,value in memory[name].items():f.write(f'{index:x} {at:x} {value:x}\n')
    for at,value in memory['EXTERNAL'].items():f.write(f'0 {at:x} {value:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';b=a.original_build;binary=scratch/'original'
   nativeFlags=['c++','-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   for name,mode in [('native',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
    native=scratch/name
    run([*nativeFlags,*mode,root/'tests/ti2_primary_control_frontend_test.cpp',root/'tests/allocation_probe.cpp','-o',native]);run([native])
   cmd=['c++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/primary_alternate_check.cpp',b/'dsp/dsp56kEmu/libdsp56kEmu.a',b/'dsp/dsp56kBase/libdsp56kBase.a',b/'dsp/asmjit/libasmjit.a','-lpthread','-o',binary]
   report['original_builds']=[]
   for mode,extra in [('o2',[]),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
    compile_cmd=cmd[:1]+extra+cmd[1:] if not extra else [cmd[0],*[x for x in cmd[1:] if x!='-O2'],*extra]
    run(compile_cmd);result=run([binary,seed]);mappings=result.stdout.count('MMU based DSP memory setup successful')
    report['original_builds'].append(dict(mode=mode,binary_sha256=sha256(binary),mmu_mappings=mappings))
    if mappings!=1 or result.stderr:raise RuntimeError('Original MMU/fault gate failed')
 finally:
  report['scratch_removed']=not scratch.exists();report['source_stable']=report['source_sha256']=={str(x.relative_to(root)):sha256(x) for x in files};write_json(a.output,report)
 if not report['source_stable']:raise RuntimeError('Source changed during qualification')
if __name__=='__main__':main()
