#!/usr/bin/env python3
"""Qualify literal cache FFT, authored bands and actual packed-source joins."""
import argparse,importlib.util,json,os,subprocess
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256,write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract,require
FIRMWARE_SHA256='8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a'

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for key in ('firmware','original-source','original-build','output'):p.add_argument('--'+key,type=Path,required=True)
 p.add_argument('--development-include',type=Path,help='Explicit unpublished shared-addressing headers for development; omit for final installed-pin gate')
 a=p.parse_args();root=Path(__file__).resolve().parents[1];require(not a.output.exists(),'Use a fresh receipt');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware');_,_,memory,origin=extract(a.firmware.read_bytes());include=a.development_include.resolve() if a.development_include else Path(get_include())
 names=['include/virion/ti2_wave_cache_fft.hpp','include/virion/ti2_wave_cache_producer.hpp','comparison/reference/bit_reversed_address_check.cpp','comparison/reference/wave_cache_fft_check.cpp','comparison/reference/wave_cache_frame_check.cpp','comparison/reference/wave_cache_pipeline_check.cpp','tests/ti2_wave_cache_fft_test.cpp','research/check_wave_cache_fft.py'];initial={name:sha256(root/name) for name in names}
 spec=importlib.util.spec_from_file_location('reference_diagnostics',root/'comparison/reference_diagnostics.py');diagnostics=importlib.util.module_from_spec(spec);spec.loader.exec_module(diagnostics)
 cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp';libraries=[libs/name for name in ('dsp56kEmu/libdsp56kEmu.a','dsp56kBase/libdsp56kBase.a','asmjit/libasmjit.a')]
 report=dict(**origin,scope='Literal5FD0D FFT,5FCA2 frequency arrays/all-band frame publication and all99 actual packed resources across1014frames. Source compiler, scheduler budget admission, final workspace restore/deferred free and complete normal renderer are distinct owners.',pending_published_addressing_qualification=bool(a.development_include),source_sha256=initial,shared_addressing_sha256=sha256(include/'dsp_lab/runtime_addressing.hpp'),shared_include=str(include),original_libraries_sha256={str(path):sha256(path) for path in libraries},runs=[]);scratch=None
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed'
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,w in memory[name].items():f.write(f'{area:x} {at:x} {w:x}\n')
    for at,w in memory['EXTERNAL'].items():f.write(f'0 {at:x} {w:x}\n')
   report['seed_sha256']=sha256(seed);env=dict(os.environ,TMPDIR=str(scratch));env.pop('PYTHONPATH',None)
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1','-I'+str(root/'include'),'-I'+str(include)]
   def run(name,cmd,original=False):
    r=subprocess.run(list(map(str,cmd)),cwd=root,capture_output=True,text=True,env=env,timeout=600);item=dict(name=name,exit=r.returncode,command=list(map(str,cmd)),stdout=r.stdout,stderr=r.stderr);report['runs'].append(item);write_json(a.output,report);print(name,r.returncode,r.stdout[-1600:],r.stderr[-2400:],flush=True);require(r.returncode==0 and not r.stderr,name+' failed')
    if original:
     log=scratch/'original.log';log.write_text(r.stdout);item['diagnostics']=diagnostics.check_reference_log(log);require(r.stdout.count('MMU based DSP memory setup successful')==1 and 'fallback' not in r.stdout.lower() and 'Configured multiple-wrap-around' not in r.stdout,'Clean genuine MMU reference required');item['diagnostics']['mmu_mappings']=1
   report['compiler']=subprocess.run(['c++','--version'],capture_output=True,text=True,check=True).stdout
   for mode,opts in [('o2',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
    native=scratch/('native-'+mode);run(mode+'-native-build',['c++',*flags,*opts,root/'tests/ti2_wave_cache_fft_test.cpp',root/'tests/allocation_probe.cpp','-o',native]);run(mode+'-native',[native])
    for stem in ('bit_reversed_address','wave_cache_fft','wave_cache_frame','wave_cache_pipeline'):
     binary=scratch/(stem+'-'+mode);run(stem+'-'+mode+'-build',['c++',*flags,*opts,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference'/(stem+'_check.cpp'),*libraries,'-lpthread','-o',binary]);report.setdefault('original_binary_sha256',{})[stem+'-'+mode]=sha256(binary);run(stem+'-'+mode+'-original',[binary] if stem=='bit_reversed_address' else [binary,seed],True)
   report['source_stable']=initial=={name:sha256(root/name) for name in names};require(report['source_stable'],'Source mutation during qualification')
 finally:
  report['scratch_removed']=scratch is None or not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
