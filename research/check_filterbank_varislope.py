#!/usr/bin/env python3
"""Run exact private VariSlope control/audio/conditional-owner instruction gates."""
import argparse,importlib.util,json,subprocess,importlib.metadata
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_filterbank_varislope import recover,plan,FIRMWARE_SHA256
from extract_filterbank_xfade import recover as legacy_recover,plan as legacy_plan,control_tables as legacy_tables
from extract_biquad_denominator import resource as denominator_resource

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('firmware','original-source','original-build','output'):p.add_argument('--'+name,type=Path,required=True)
 p.add_argument('--cases',type=int,default=131328);p.add_argument('--ubsan',action='store_true');p.add_argument('--live-context-directory',type=Path);a=p.parse_args();root=Path(__file__).resolve().parents[1]
 require(not a.output.exists(),'Use fresh receipt');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware');_,_,memory,origin=extract(a.firmware.read_bytes());profiles,payload=recover(memory)
 spec=importlib.util.spec_from_file_location('virion_reference_diagnostics',root/'comparison/reference_diagnostics.py');diagnostics=importlib.util.module_from_spec(spec);spec.loader.exec_module(diagnostics)
 frozen=sorted((root/'include/virion').glob('*.hpp'))+sorted((root/'tests').glob('ti2_*_test.cpp'))+[Path(__file__),root/'research/extract_filterbank_varislope.py',root/'comparison/reference/filterbank_varislope_check.cpp',root/'comparison/reference/filterbank_xfade_check.cpp'];initial={str(p.relative_to(root)):sha256(p) for p in frozen}
 report=dict(**origin,scope='VariSlope9–11 original instruction helpers, actual in-place MAIN port pattern, retained conditional stereo sections; not complete MAIN, normal host scheduler or hardware qualification',runs=[],cases=a.cases,ubsan=a.ubsan,dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')));scratch=None
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed';resource=scratch/'varislope.bin';resource.write_bytes(payload)
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,w in memory[name].items():f.write(f'{area:x} {at:x} {w:x}\n')
    for at,w in memory['EXTERNAL'].items():f.write(f'0 {at:x} {w:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp';binary=scratch/'original';source=root/'comparison/reference/filterbank_varislope_check.cpp'
   flags=['-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   if a.ubsan:flags+=['-fsanitize=undefined','-fno-sanitize-recover=all']
   def run(name,cmd,original=False):
    r=subprocess.run(list(map(str,cmd)),capture_output=True,text=True,timeout=300);item=dict(name=name,exit=r.returncode,command=list(map(str,cmd)),stdout=r.stdout,stderr=r.stderr);report['runs'].append(item);print(name,r.returncode,r.stdout,r.stderr,flush=True)
    require(r.returncode==0 and not r.stderr,name+' failed')
    if original:
     log=scratch/'original.log';log.write_text(r.stdout);require(r.stdout.count('MMU based DSP memory setup successful')==1,'Genuine MMU required');item['diagnostics']=dict(**diagnostics.check_reference_log(log),mmu_mappings=1)
   run('original-build',['c++',*flags,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',source,libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary])
   actual=None
   if a.live_context_directory:
    rates=[];report['live_context_sha256']={}
    for rate in (44100,48000):
     path=a.live_context_directory/f'context-{rate}.json';d=json.loads(path.read_text());require(d['firmware_sha256']==FIRMWARE_SHA256 and d['diagnostics']['emulator_faults']==0 and d['diagnostics']['mmu_mappings']==2,'Invalid actual rate context');report['live_context_sha256'][str(rate)]=sha256(path)
     for snapshot in d['snapshots']:
      for core in snapshot['cores']:
       w=core['y43'];rates.append(w-0x1000000 if w&0x800000 else w)
    report['actual_two_dsp_rate_words']=len(rates);report['actual_context_scope']='Actual Y43 only; Y16 is authenticated bootstrap1 and cooldown reloads are explicit independent scalar test inputs';actual=scratch/'actual-rates';actual.write_text(''.join(str(w)+'\n' for w in rates))
   report['reference_binary_sha256']=sha256(binary);report['seed_sha256']=sha256(seed)
   report['original_library_sha256']={str(path.relative_to(a.original_build)):sha256(path) for path in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
   report['shared_headers_sha256']={name:sha256(Path(get_include())/'dsp_lab'/name) for name in ('runtime_fixed_filters.hpp','runtime_fixed_interpolation.hpp','runtime_integer.hpp','words.hpp')}
   report['compiler']=subprocess.run(['c++','--version'],capture_output=True,text=True,check=True).stdout
   for profile in profiles:
    path=scratch/f'selector{profile["selector"]}.plan';path.write_text(plan(profile));run(f'original-generated-{profile["selector"]}',[binary,seed,path,resource,profile['selector'],a.cases],True)
    if actual:run(f'original-actual-rates-{profile["selector"]}',[binary,seed,path,resource,profile['selector'],a.cases,actual],True)
   legacy=scratch/'legacy-original';run('legacy-original-build',['c++',*flags,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/filterbank_xfade_check.cpp',libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',legacy])
   oldTables=scratch/'xfade.bin';oldTables.write_bytes(legacy_tables(memory));oldDenominator=scratch/'denominator.bin';oldDenominator.write_bytes(denominator_resource(memory))
   for profile in legacy_recover(memory)['profiles']:
    path=scratch/'legacy.plan';path.write_text(legacy_plan(profile));run(f'original-legacy-xfade-{profile["selector"]}',[legacy,seed,path,profile['selector'],128,oldTables,oldDenominator],True)
   for stem in ('ti2_control_varislope','ti2_filterbank_xfade','ti2_word_output','ti2_control_classic_chorus','ti2_filterbank_comb','ti2_distortion_common_graph','ti2_classic_reverb','ti2_control_raw511_late_delay'):
    native=scratch/stem;run(stem+'-build',['c++',*flags,root/'tests'/(stem+'_test.cpp'),root/'tests/allocation_probe.cpp','-o',native]);run(stem+'-synthetic',[native])
    if stem=='ti2_control_varislope':run(stem+'-original-resource',[native,resource])
   report['source_stable']=initial=={str(p.relative_to(root)):sha256(p) for p in frozen};require(report['source_stable'],'Source changed during qualification');report['initial_source_sha256']=initial
   report['source_sha256']={str(p.relative_to(root)):sha256(p) for p in (source,root/'include/virion/ti2_filterbank_varislope.hpp',root/'research/extract_filterbank_varislope.py',root/'research/check_filterbank_varislope.py')};report['resource_sha256']=sha256(resource)
 finally:
  report['scratch_removed']=scratch is None or not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
