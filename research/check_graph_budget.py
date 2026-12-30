#!/usr/bin/env python3
"""Original TI2 scalar graph governor/accounting differential; no audio claim."""
import argparse
from pathlib import Path
import subprocess
from dsp_lab.provenance import sha256,write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('firmware','original-source','original-build','dsp-include','output'):p.add_argument('--'+name,type=Path,required=True)
 a=p.parse_args();root=Path(__file__).resolve().parents[1]
 if a.output.exists():raise ValueError('Use fresh output')
 _,_,memory,provenance=extract(a.firmware.read_bytes());report={**provenance,'scope':'Exact original scalar governor, ring meter and accounting; graph/source/retirement side-effect ownership separately required','runs':[]}
 def run(cmd):
  r=subprocess.run([str(x) for x in cmd],capture_output=True,text=True,timeout=180)
  report['runs'].append({'command':[str(x) for x in cmd],'exit':r.returncode,'stdout':r.stdout,'stderr':r.stderr});print(r.returncode,r.stdout[-3000:],r.stderr[-3000:],flush=True)
  if r.returncode:raise RuntimeError('check failed')
  return r
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed'
   with seed.open('w') as f:
    for i,name in enumerate(('P','X','Y')):
     for addr,value in memory[name].items():f.write(f'{i:x} {addr:x} {value:x}\n')
    for addr,value in memory['EXTERNAL'].items():f.write(f'0 {addr:x} {value:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';build=a.original_build;binary=scratch/'original'
   flags=['c++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(a.dsp_include),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   for name,mode in (('native',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])):
    native=scratch/name
    run([*flags,*mode,root/'tests/ti2_graph_budget_test.cpp',root/'tests/allocation_probe.cpp','-o',native]);run([native])
   run([*flags,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/graph_budget_check.cpp',build/'dsp/dsp56kEmu/libdsp56kEmu.a',build/'dsp/dsp56kBase/libdsp56kBase.a',build/'dsp/asmjit/libasmjit.a','-lpthread','-o',binary]);report['binary_sha256']=sha256(binary);report['source_sha256']={name:sha256(root/name) for name in ('include/virion/ti2_graph_budget.hpp','comparison/reference/graph_budget_check.cpp','tests/ti2_graph_budget_test.cpp')}
   r=run([binary,seed]);report['mmu_mappings']=r.stdout.count('MMU based DSP memory setup successful')
   if report['mmu_mappings']!=1 or r.stderr:raise RuntimeError('MMU/fault gate failed')
 finally:
  report['scratch_removed']=not scratch.exists();write_json(a.output,report)
if __name__=='__main__':main()
