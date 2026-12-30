#!/usr/bin/env python3
"""Qualify retained Single-part Smooth owner dispatch against actual firmware."""
import argparse
import importlib.metadata
import json
import subprocess
import sys
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('firmware','original-source','original-build','output'):p.add_argument('--'+name,type=Path,required=True)
 a=p.parse_args();root=Path(__file__).resolve().parents[1]
 if a.output.exists():raise ValueError('Use a fresh private receipt')
 sys.path.insert(0,str(root/'comparison'));from reference_diagnostics import check_reference_log
 _,program,memory,origin=extract(a.firmware.read_bytes())
 names=('include/virion/ti2_control_smooth.hpp','include/virion/ti2_control_cadence.hpp','include/virion/ti2_control_receivers.hpp','include/virion/ti2_control_runtime.hpp','include/virion/ti2_live_controls.hpp','include/virion/ti2_live_parameter_bindings.hpp','include/virion/ti2_canonical_live_controls.hpp','include/virion/ti2_canonical_control_receivers.hpp','include/virion/ti2_matrix_word_source.hpp','include/virion/engine.hpp','comparison/reference/control_owned_check.cpp','research/check_control_owned.py','tests/ti2_live_controls_test.cpp','tests/ti2_live_parameter_bindings_test.cpp','tests/ti2_canonical_live_controls_test.cpp')
 report=dict(**origin,scope='Retained Single-part owner dispatch, not whole renderer',checks=[],source_sha256={n:sha256(root/n) for n in names},dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
 def run(name,cmd,original=False):
  result=subprocess.run([str(x) for x in cmd],capture_output=True,text=True,timeout=240)
  row=dict(name=name,command=[str(x) for x in cmd],exit=result.returncode,stdout=result.stdout,stderr=result.stderr);report['checks'].append(row)
  print(name,result.returncode,flush=True)
  if '-o' in cmd:
   binary=Path(cmd[cmd.index('-o')+1]);row['binary_sha256']=sha256(binary) if binary.exists() else None
  if result.returncode:raise RuntimeError(name)
  if original:
   log=w/(name+'.log');log.write_text(result.stdout+result.stderr);row['diagnostics']=check_reference_log(log)
   notices=[line.strip() for line in result.stdout.splitlines() if 'mmu' in line.lower() or 'fallback' in line.lower()]
   if notices!=['MemoryBuffer@213: MMU based DSP memory setup successful'] or result.stderr:raise RuntimeError('Unqualified original memory/diagnostics')
 try:
  with audio_workspace() as w:
   paths=[w/'internal.words',w/'program.words',w/'clocks.words']
   paths[0].write_text(''.join(f'{memory["P"].get(at,0):06x}\n' for at in range(0x2000)))
   paths[1].write_text(''.join(f'{program.get(at,0):06x}\n' for at in range(0x4f000,0x60000)))
   paths[2].write_text(''.join(f'{memory["EXTERNAL"][0x48575+i]:06x}\n' for i in range(22)))
   report['private_resource_sha256']={x.name:sha256(x) for x in paths}
   cpu=a.original_source/'source/cpu/dsp56300/source';lib=a.original_build/'dsp'
   libraries=[lib/'dsp56kEmu/libdsp56kEmu.a',lib/'dsp56kBase/libdsp56kBase.a',lib/'asmjit/libasmjit.a']
   report['libraries_sha256']={str(x.relative_to(a.original_build)):sha256(x) for x in libraries}
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   for mode,extra in [('o2',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
    binary=w/('original-'+mode)
    run(mode+'-original-build',['c++',*flags,*extra,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/control_owned_check.cpp',*libraries,'-lpthread','-o',binary])
    run(mode+'-original-test',[binary,*paths],True)
    for stem in ('ti2_live_controls','ti2_live_parameter_bindings','ti2_canonical_live_controls','ti2_control_runtime','ti2_control_smooth','ti2_control_cadence','ti2_control_receivers','ti2_matrix_source_receivers'):
     binary=w/(stem+'-'+mode)
     run(stem+'-'+mode+'-build',['c++',*flags,*extra,root/'tests'/(stem+'_test.cpp'),root/'tests/allocation_probe.cpp','-o',binary])
     run(stem+'-'+mode+'-test',[binary])
 finally:
  report['source_stable']=report['source_sha256']=={n:sha256(root/n) for n in names};report['scratch_removed']=not w.exists()
  a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
