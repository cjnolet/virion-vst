#!/usr/bin/env python3
"""Qualify actual matrix LFO/envelope/primary destinations and canonical source state."""
import argparse,json,importlib.metadata,subprocess,sys
from pathlib import Path
from dsp_lab.workspace import audio_workspace
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract
from extract_matrix_word_resources import resource as matrix_resource
from extract_primary_control_receivers import recover as primary_resource
from extract_lfo_control import recover as lfo_resource
from extract_part_control import recover as envelope_resource
from extract_lfo_word_resources import recover as wave_resource
from extract_noise_color import recover as noise_resource

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('firmware','original-source','original-build','output'):p.add_argument('--'+name,type=Path,required=True)
 p.add_argument('--original-only',action='store_true');a=p.parse_args();root=Path(__file__).resolve().parents[1]
 if a.output.exists():raise ValueError('Use a fresh private receipt')
 sys.path.insert(0,str(root/'comparison'));from reference_diagnostics import check_reference_log
 _,_,memory,origin=extract(a.firmware.read_bytes())
 primary,meta=primary_resource(memory);lfo,lfo_meta=lfo_resource(memory);env,_,env_meta=envelope_resource(memory)
 assert meta==lfo_meta==env_meta
 report=dict(**origin,scope='Original full128-entry matrix destination catalog into canonical voice/part/FX control consumers; no full-renderer claim',baseline_tree='be9eac8c0a89209574d12c5a949b289e61c4dfbf',seed=610061,checks=[],dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
 names=('include/virion/ti2_canonical_control_receivers.hpp', 'include/virion/ti2_canonical_control_tables.hpp', 'include/virion/ti2_part_control_owner.hpp', 'include/virion/ti2_canonical_matrix_routes.hpp', 'include/virion/ti2_matrix_word_source.hpp', 'include/virion/ti2_matrix_target.hpp', 'include/virion/ti2_primary_control_receivers.hpp', 'include/virion/ti2_lfo_control_owner.hpp', 'include/virion/ti2_matrix_source_receivers.hpp', 'include/virion/ti2_matrix_primary_receivers.hpp', 'comparison/reference/canonical_dynamic_matrix_check.cpp', 'research/check_canonical_dynamic_matrix.py', 'tests/ti2_canonical_control_receivers_test.cpp', 'tests/ti2_canonical_control_tables_test.cpp', 'include/virion/ti2_control_smooth.hpp', 'include/virion/ti2_control_receivers.hpp', 'include/virion/ti2_control_runtime.hpp', 'include/virion/ti2_live_controls.hpp')
 report['source_sha256']={name:sha256(root/name) for name in names}
 def run(name,cmd,original=False):
  result=subprocess.run([str(x) for x in cmd],capture_output=True,text=True,timeout=240)
  report['checks'].append(dict(name=name,exit=result.returncode,stdout=result.stdout,stderr=result.stderr,command=[str(x) for x in cmd]));print(name,result.returncode,flush=True)
  if '-o' in cmd:
   path=Path(cmd[cmd.index('-o')+1]);report['checks'][-1]['binary_sha256']=sha256(path) if path.exists() else None
  if result.returncode:raise RuntimeError(name)
  if original:
   log=w/(name+'.log');log.write_text(result.stdout+result.stderr);diagnostics=check_reference_log(log)
   notices=[line.strip() for line in result.stdout.splitlines() if 'mmu' in line.lower() or 'fallback' in line.lower()]
   if notices!=['MemoryBuffer@213: MMU based DSP memory setup successful'] or result.stderr:raise RuntimeError('Unqualified original memory/diagnostics')
   diagnostics['mmu_mappings']=1;report['checks'][-1]['diagnostics']=diagnostics
 try:
  with audio_workspace() as w:
   seed=w/'seed';paths=[]
   for name,data in (('matrix.bin',matrix_resource(memory)),('primary.bin',primary),('metadata.bin',meta),('lfo.bin',lfo),('envelope.bin',env),('waves.txt',wave_resource(memory).encode()),('noise.bin',noise_resource(memory)[0])):
    path=w/name;path.write_bytes(data);paths.append(path)
   with seed.open('w') as f:
    for area,label in enumerate(('P','X','Y')):
     for at,value in memory[label].items():f.write(f'{area:x} {at:x} {value:x}\n')
    for at,value in memory['EXTERNAL'].items():f.write(f'0 {at:x} {value:x}\n')
   report['private_resource_sha256']={p.name:sha256(p) for p in paths}
   cpu=a.original_source/'source/cpu/dsp56300/source';lib=a.original_build/'dsp'
   libraries=[lib/'dsp56kEmu/libdsp56kEmu.a',lib/'dsp56kBase/libdsp56kBase.a',lib/'asmjit/libasmjit.a']
   report['libraries_sha256']={str(p.relative_to(a.original_build)):sha256(p) for p in libraries}
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   for mode,extra in [('o2',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
    binary=w/('original-'+mode)
    run(mode+'-original-build',['c++',*flags,*extra,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/canonical_dynamic_matrix_check.cpp',*libraries,'-lpthread','-o',binary])
    run(mode+'-original-test',[binary,seed,*paths],original=True)
    if not a.original_only:
     for stem in ('ti2_canonical_control_tables','ti2_canonical_control_receivers','ti2_matrix_source_receivers','ti2_matrix_primary_receivers','ti2_matrix_word_source','ti2_primary_control_receivers','ti2_lfo_control_owner','ti2_part_control_owner'):
      binary=w/(stem+'-'+mode)
      run(stem+'-'+mode+'-build',['c++',*flags,*extra,root/'tests'/(stem+'_test.cpp'),root/'tests/allocation_probe.cpp','-o',binary])
      run(stem+'-'+mode+'-test',[binary])
 finally:
  report['source_stable']=report['source_sha256']=={name:sha256(root/name) for name in names};report['scratch_removed']=not w.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
