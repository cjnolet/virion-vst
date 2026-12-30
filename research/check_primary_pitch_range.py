#!/usr/bin/env python3
"""Qualify full original P8F5 pitch and raw-control oscillator continuation."""
import argparse,subprocess,importlib.metadata,json
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract
from extract_primary_control_receivers import recover

def main():
 parser=argparse.ArgumentParser(description=__doc__)
 for name in ('firmware','original-source','original-build','output'):parser.add_argument('--'+name,type=Path,required=True)
 args=parser.parse_args();root=Path(__file__).resolve().parents[1]
 if args.output.exists():raise ValueError('Use a fresh output receipt')
 _,_,memory,origin=extract(args.firmware.read_bytes());payload,metadata=recover(memory)
 names=('comparison/reference/primary_pitch_range_check.cpp','comparison/reference/primary_saw_source_check.cpp','comparison/reference/primary_coupled_source_check.cpp','comparison/reference/primary_coupled_word_check.cpp','comparison/reference/primary_saw_word_check.cpp','tests/ti2_primary_pitch_range_test.cpp','research/check_primary_pitch_range.py')
 files=[*sorted((root/'include/virion').glob('ti2_primary*.hpp')),*[root/name for name in names]]
 report=dict(**origin,scope='Original P8F5 56-bit accumulator/publication and full raw coarse/fine/keyfollow continued ordinary/coupled source; not complete instrument or alternate quality',checks=[],
             source_sha256={str(p.relative_to(root)):sha256(p) for p in files},dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
 def run(name,command,original=False):
  result=subprocess.run([str(v) for v in command],capture_output=True,text=True,timeout=240)
  report['checks'].append(dict(name=name,command=[str(v) for v in command],exit=result.returncode,stdout=result.stdout,stderr=result.stderr))
  if '-o' in command:
   binary=Path(command[command.index('-o')+1]);report['checks'][-1]['binary_sha256']=sha256(binary) if binary.exists() else None
  print(name,result.returncode,flush=True)
  if result.returncode:raise RuntimeError(name+': '+result.stderr)
  if original and (result.stdout.count('MMU based DSP memory setup successful')!=1 or result.stderr):raise RuntimeError('Unqualified original MMU/diagnostics')
 try:
  with audio_workspace() as scratch:
   (scratch/'primary.bin').write_bytes(payload);(scratch/'metadata.bin').write_bytes(metadata)
   report['resources_sha256']={p.name:sha256(p) for p in scratch.glob('*.bin')}
   seed=scratch/'seed'
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,value in memory[name].items():f.write(f'{area:x} {at:x} {value:x}\n')
    for at,value in memory['EXTERNAL'].items():f.write(f'0 {at:x} {value:x}\n')
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   cpu=args.original_source/'source/cpu/dsp56300/source';lib=args.original_build/'dsp'
   libraries=[lib/'dsp56kEmu/libdsp56kEmu.a',lib/'dsp56kBase/libdsp56kBase.a',lib/'asmjit/libasmjit.a']
   report['libraries_sha256']={str(p.relative_to(args.original_build)):sha256(p) for p in libraries}
   for mode,extra in [('o2',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
    for stem in ('ti2_primary_pitch_range','ti2_primary_control_frontend','ti2_primary_saw_source','ti2_primary_saw_word','ti2_primary_coupled_source','ti2_primary_coupled_word','ti2_primary_word_ingress','ti2_primary_control_receivers'):
     binary=scratch/(stem+'-'+mode)
     run(stem+'-'+mode+'-build',['c++',*flags,*extra,root/'tests'/(stem+'_test.cpp'),root/'tests/allocation_probe.cpp','-o',binary])
     run(stem+'-'+mode+'-test',[binary])
    for stem in ('primary_pitch_range','primary_saw_source','primary_coupled_source','primary_coupled_word','primary_saw_word'):
     binary=scratch/(stem+'-'+mode)
     run(stem+'-'+mode+'-build',['c++',*flags,*extra,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference'/(stem+'_check.cpp'),*libraries,'-lpthread','-o',binary])
     run(stem+'-'+mode+'-original',[binary,seed],original=True)
     if stem=='primary_saw_source':
      for cohort,options in [('legacy-receivers',[]),('high-fine',['--high-pitch']),('full-pitch',['--full-pitch']),('coupled-pitch',['--coupled-pitch'])]:
       run(cohort+'-'+mode+'-original',[binary,seed,scratch/'primary.bin',scratch/'metadata.bin',*options],original=True)
 finally:
  report['source_stable']=report['source_sha256']=={str(p.relative_to(root)):sha256(p) for p in files}
  report['scratch_removed']=not scratch.exists();args.output.parent.mkdir(parents=True,exist_ok=True);write_json(args.output,report)
 if not report['source_stable']:raise RuntimeError('Source changed during qualification')
if __name__=='__main__':main()
