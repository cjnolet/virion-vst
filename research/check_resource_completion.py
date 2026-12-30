#!/usr/bin/env python3
"""Original deferred resource free/DMA body qualification; no timing or audio claim."""
import argparse,subprocess
from pathlib import Path
from dsp_lab.provenance import write_json,sha256
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract
from extract_resource_completion import recover

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('firmware','original-source','original-build','dsp-include','output'):p.add_argument('--'+name,type=Path,required=True)
 a=p.parse_args();root=Path(__file__).resolve().parents[1]
 if a.output.exists():raise ValueError('Use a fresh output receipt')
 _,_,memory,provenance=extract(a.firmware.read_bytes());report=dict(**provenance,scope=__doc__,seed=450045,runs=[])
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed';boot=scratch/'resource-boot.bin';boot.write_bytes(recover(memory))
   with seed.open('w') as f:
    for index,name in enumerate(('P','X','Y')):
     for address,value in memory[name].items():f.write(f'{index:x} {address:x} {value:x}\n')
    for address,value in memory['EXTERNAL'].items():f.write(f'0 {address:x} {value:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';build=a.original_build;binary=scratch/'check'
   cmd=['c++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-I'+str(root/'include'),'-I'+str(a.dsp_include),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1','-isystem',str(cpu),'-isystem',str(cpu/'asmjit/src'),str(root/'comparison/reference/resource_completion_check.cpp'),str(build/'dsp/dsp56kEmu/libdsp56kEmu.a'),str(build/'dsp/dsp56kBase/libdsp56kBase.a'),str(build/'dsp/asmjit/libasmjit.a'),'-lpthread','-o',str(binary)]
   for command in (cmd,[str(binary),str(seed),str(boot)]):
    proc=subprocess.run(command,capture_output=True,text=True,timeout=180);report['runs'].append(dict(command=command,exit=proc.returncode,stdout=proc.stdout,stderr=proc.stderr));print(proc.stdout[-2000:],proc.stderr[-2000:],flush=True)
    if proc.returncode:raise RuntimeError('Original resource checker failed')
   report['mmu_mappings']=report['runs'][-1]['stdout'].count('MMU based DSP memory setup successful')
   if report['mmu_mappings']!=1 or report['runs'][-1]['stderr']:raise RuntimeError('Original MMU/fault gate failed')
 finally:
  report['scratch_removed']=not scratch.exists();report['source_sha256']={name:sha256(root/name) for name in ('include/virion/ti2_resource_completion.hpp','include/virion/ti2_work_retirement.hpp','comparison/reference/resource_completion_check.cpp','tests/ti2_resource_completion_test.cpp')};write_json(a.output,report)
if __name__=='__main__':main()
