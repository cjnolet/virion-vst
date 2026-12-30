#!/usr/bin/env python3
"""Check exact dispatched primary controls against original TI2 instructions."""
import argparse,subprocess,importlib.metadata,json
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract
from extract_primary_control_receivers import recover

def main():
 ap=argparse.ArgumentParser(description=__doc__)
 for n in ('firmware','original-source','original-build','output'):ap.add_argument('--'+n,type=Path,required=True)
 a=ap.parse_args()
 if a.output.exists():raise ValueError('Use a fresh output receipt')
 root=Path(__file__).resolve().parents[1]
 _,_,memory,origin=extract(a.firmware.read_bytes());payload,metadata=recover(memory)
 report=dict(**origin,scope='Original primary receiver component; not automatic full synthesis',source_sha256=sha256(root/'comparison/reference/primary_control_receivers_check.cpp'),header_sha256=sha256(root/'include/virion/ti2_primary_control_receivers.hpp'),driver_sha256=sha256(Path(__file__)),extractor_sha256=sha256(root/'research/extract_primary_control_receivers.py'),dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')),checks=[])
 files=[*sorted((root/'include/virion').glob('ti2_primary*.hpp')),root/'include/virion/ti2_part_control_owner.hpp',root/'tests/ti2_primary_control_receivers_test.cpp',root/'comparison/reference/primary_saw_source_check.cpp']
 report['source_sha256']={str(p.relative_to(root)):sha256(p) for p in files}
 def run(name,cmd):
  p=subprocess.run([str(x) for x in cmd],capture_output=True,text=True,timeout=240);report['checks'].append(dict(name=name,exit=p.returncode,stdout=p.stdout,stderr=p.stderr,command=[str(x) for x in cmd]));print(name,p.returncode,flush=True)
  if '-o' in cmd:
   binary=Path(cmd[cmd.index('-o')+1]);report['checks'][-1]['binary_sha256']=sha256(binary) if binary.exists() else None
  if p.returncode:raise RuntimeError(name+': '+p.stderr)
  return p
 try:
  with audio_workspace() as scratch:
   (scratch/'primary.bin').write_bytes(payload);(scratch/'receivers.bin').write_bytes(metadata)
   report['resources_sha256']={p.name:sha256(p) for p in scratch.glob('*.bin')}
   seed=scratch/'seed'
   with seed.open('w') as f:
    for area,label in enumerate(('P','X','Y')):
     for address,value in memory[label].items():f.write(f'{area:x} {address:x} {value:x}\n')
    for address,value in memory['EXTERNAL'].items():f.write(f'0 {address:x} {value:x}\n')
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   for name,extra in [('native',['-O2']),('native-ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
    binary=scratch/name;run(name+'-build',['c++',*flags,*extra,root/'tests/ti2_primary_control_receivers_test.cpp',root/'tests/allocation_probe.cpp','-o',binary]);run(name+'-test',[binary])
   cpu=a.original_source/'source/cpu/dsp56300/source';lib=a.original_build/'dsp'
   report['libraries_sha256']={str(p.relative_to(a.original_build)):sha256(p) for p in (lib/'dsp56kEmu/libdsp56kEmu.a',lib/'dsp56kBase/libdsp56kBase.a',lib/'asmjit/libasmjit.a')}
   for name,extra in [('original',['-O2']),('original-ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
    binary=scratch/name
    run(name+'-build',['c++',*flags,*extra,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/primary_control_receivers_check.cpp',lib/'dsp56kEmu/libdsp56kEmu.a',lib/'dsp56kBase/libdsp56kBase.a',lib/'asmjit/libasmjit.a','-lpthread','-o',binary])
    r=run(name+'-test',[binary,seed,scratch/'primary.bin',scratch/'receivers.bin'])
    if r.stdout.count('MMU based DSP memory setup successful')!=1 or r.stderr:raise RuntimeError('Unqualified original MMU/diagnostics')
    chain=scratch/(name+'-continued')
    run(name+'-continued-build',['c++',*flags,*extra,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/primary_saw_source_check.cpp',lib/'dsp56kEmu/libdsp56kEmu.a',lib/'dsp56kBase/libdsp56kBase.a',lib/'asmjit/libasmjit.a','-lpthread','-o',chain])
    if name=='original':
     r=run('preserved-default-source-test',[chain,seed])
     if r.stdout.count('MMU based DSP memory setup successful')!=1 or r.stderr:raise RuntimeError('Unqualified default source MMU/diagnostics')
    r=run(name+'-continued-test',[chain,seed,scratch/'primary.bin',scratch/'receivers.bin'])
    if r.stdout.count('MMU based DSP memory setup successful')!=1 or r.stderr:raise RuntimeError('Unqualified continued original MMU/diagnostics')
 finally:
  report['source_stable']=report['source_sha256']=={str(p.relative_to(root)):sha256(p) for p in files};report['scratch_removed']=not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
 if not report['source_stable']:raise RuntimeError('Source changed during qualification')
if __name__=='__main__':main()
