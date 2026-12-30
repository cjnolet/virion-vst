#!/usr/bin/env python3
"""Qualify signed pre-512 Smooth and ordered canonical queue-store adoption."""
import argparse,subprocess,json,importlib.metadata,sys
from pathlib import Path
from dsp_lab.workspace import audio_workspace
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract
from extract_matrix_word_resources import resource

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for n in ('firmware','original-source','original-build','output'):p.add_argument('--'+n,type=Path,required=True)
 a=p.parse_args();root=Path(__file__).resolve().parents[1]
 sys.path.insert(0,str(root/'comparison'));from reference_diagnostics import check_reference_log
 _,_,memory,origin=extract(a.firmware.read_bytes())
 report=dict(**origin,scope='Actual signed pre512 performance descriptor Smooth and original P51ADD cancellation during a primary callback; no oscillator/audio claim',checks=[],dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
 def run(name,cmd):
  try:r=subprocess.run([str(x) for x in cmd],capture_output=True,text=True,timeout=100)
  except subprocess.TimeoutExpired as failure:
   report['checks'].append(dict(name=name,timeout=True,stdout=(failure.stdout or b'').decode() if isinstance(failure.stdout,bytes) else failure.stdout,stderr=(failure.stderr or b'').decode() if isinstance(failure.stderr,bytes) else failure.stderr));raise
  report['checks'].append(dict(name=name,exit=r.returncode,stdout=r.stdout,stderr=r.stderr,command=[str(x) for x in cmd]));print(name,r.returncode,flush=True)
  if '-o' in cmd:
   binary=Path(cmd[cmd.index('-o')+1])
   if binary.is_file():report['checks'][-1]['binary_sha256']=sha256(binary)
  elif Path(cmd[0]).is_file():report['checks'][-1]['binary_sha256']=sha256(Path(cmd[0]))
  if r.returncode:raise RuntimeError(name)
  return r
 try:
  with audio_workspace() as w:
   seed=w/'seed';res=w/'resource';res.write_bytes(resource(memory))
   with seed.open('w') as f:
    for area,label in enumerate(('P','X','Y')):
     for at,value in memory[label].items():f.write(f'{area:x} {at:x} {value:x}\n')
    for at,value in memory['EXTERNAL'].items():f.write(f'0 {at:x} {value:x}\n')
   report['resource_sha256']=sha256(res);report['seed_sha256']=sha256(seed);report['driver_sha256']=sha256(Path(__file__))
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp'
   flags=['-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1','-isystem',cpu,'-isystem',cpu/'asmjit/src']
   report['source_sha256']={name:sha256(root/name) for name in ('include/virion/ti2_control_smooth.hpp','include/virion/ti2_control_receivers.hpp','include/virion/ti2_control_runtime.hpp','include/virion/ti2_live_controls.hpp','comparison/reference/control_performance_queue_check.cpp','research/check_control_performance_queue.py','tests/ti2_live_queue_adoption_test.cpp','tests/ti2_canonical_control_receivers_test.cpp')}
   report['original_libraries_sha256']={str(p.relative_to(a.original_build)):sha256(p) for p in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
   for mode,extra in [('o2',[]),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
    binary=w/('original-'+mode);cpp=root/'comparison/reference/control_performance_queue_check.cpp'
    run('original-'+mode+'-build',['c++',*flags,*extra,cpp,libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary])
    r=run('original-'+mode+'-test',[binary,seed]);report.setdefault('mmu_mappings',[]).append(r.stdout.count('MMU based DSP memory setup successful'))
    if report['mmu_mappings'][-1]!=1 or r.stderr:raise RuntimeError('Unqualified reference mapping/diagnostics')
    notices=[line.strip() for line in r.stdout.splitlines() if 'mmu' in line.lower() or 'fallback' in line.lower()]
    if notices!=['MemoryBuffer@213: MMU based DSP memory setup successful']:raise RuntimeError('Unqualified original mapping notice')
    log=w/(mode+'-original.log');log.write_text(r.stdout+r.stderr);report['checks'][-1]['diagnostics']=check_reference_log(log)

    for stem in ('ti2_live_queue_adoption','ti2_live_controls','ti2_canonical_control_receivers','ti2_control_smooth','ti2_control_receivers','ti2_control_runtime','ti2_control_cadence'):
     native=w/(stem+'-'+mode)
     run(stem+'-'+mode+'-build',['c++',*flags,*extra,root/'tests'/(stem+'_test.cpp'),root/'tests/allocation_probe.cpp','-o',native])
     run(stem+'-'+mode+'-test',[native])
 finally:
  if 'source_sha256' in report:report['source_stable']=report['source_sha256']=={name:sha256(root/name) for name in report['source_sha256']}
  report['scratch_removed']=not w.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
