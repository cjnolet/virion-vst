#!/usr/bin/env python3
"""Exact original ordinary filter control/coefficient producer differential."""
import argparse,subprocess
from pathlib import Path
from dsp_lab.firmware import read_hex_words
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from reconstruct_dsp import reconstruct

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('command-words','original-source','original-build','dsp-include','output'):p.add_argument('--'+name,type=Path,required=True)
 a=p.parse_args();root=Path(__file__).resolve().parents[1]
 _,memory=reconstruct(read_hex_words(a.command_words.read_text(),word_bits=24))
 report={'scope':'Original P938/P98D ordinary owner controls and A05 shapes; not full original voice/audio','loader_sha256':sha256(a.command_words),'source_sha256':sha256(root/'comparison/reference/filter_coefficient_owner_check.cpp'),'header_sha256':sha256(root/'include/virion/ti2_filter_coefficient_owner.hpp')}
 with audio_workspace() as scratch:
  seed=scratch/'seed';binary=scratch/'check'
  with seed.open('w') as f:
   for index,area in enumerate(('P','X','Y')):
    for address,value in memory[area].items():f.write(f'{index:x} {address:x} {value:x}\n')
   for address,value in memory['EXTERNAL'].items():f.write(f'0 {address:x} {value:x}\n')
  source=a.original_source/'source/cpu/dsp56300/source';build=a.original_build/'dsp'
  cmd=['/usr/bin/c++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-I'+str(root/'include'),'-I'+str(a.dsp_include),'-isystem',str(source),'-isystem',str(source/'asmjit/src'),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1',str(root/'comparison/reference/filter_coefficient_owner_check.cpp'),str(build/'dsp56kEmu/libdsp56kEmu.a'),str(build/'dsp56kBase/libdsp56kBase.a'),str(build/'asmjit/libasmjit.a'),'-lpthread','-o',str(binary)]
  result=subprocess.run(cmd,capture_output=True,text=True);report.update(compile_status=result.returncode,compile_stderr=result.stderr)
  if not result.returncode:
   result=subprocess.run([str(binary),str(seed)],capture_output=True,text=True,timeout=120);report.update(status=result.returncode,stdout=result.stdout,stderr=result.stderr,mmu_mappings=result.stdout.count('MMU based DSP memory setup successful'))
 with_cleanup=not scratch.exists();report['scratch_removed']=with_cleanup;a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
 print(report)
 if report.get('status')!=0 or report.get('mmu_mappings')!=1 or report.get('stderr'):raise RuntimeError('Original coefficient owner differential failed')
if __name__=='__main__':main()
