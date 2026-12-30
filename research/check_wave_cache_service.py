#!/usr/bin/env python3
"""Qualify original TI2 event-interleaved waveform-cache service and DMA completion."""
import argparse,json,subprocess,importlib.metadata,importlib.util
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_wave_cache_producer import recover
FIRMWARE_SHA256='8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a'
def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('firmware','original-source','original-build','output'):p.add_argument('--'+name,type=Path,required=True)
 p.add_argument('--ubsan',action='store_true');a=p.parse_args();root=Path(__file__).resolve().parents[1];spec=importlib.util.spec_from_file_location('virion_reference_diagnostics',root/'comparison/reference_diagnostics.py');diagnostics=importlib.util.module_from_spec(spec);spec.loader.exec_module(diagnostics);require(not a.output.exists(),'Use fresh receipt');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware')
 _,_,memory,origin=extract(a.firmware.read_bytes());report=dict(**origin,scope='Exact original cache service,100source identities,1014frames, budget pauses/resumes and genuine DMA0 IRQs; normal voice renderer and hardware remain separate',runs=[],ubsan=a.ubsan,dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
 frozen=[root/'include/virion/ti2_wave_cache_service.hpp',root/'include/virion/ti2_wave_cache_fft.hpp',root/'include/virion/ti2_wave_cache_producer.hpp',root/'include/virion/ti2_wave_cache_resources.hpp',root/'research/extract_wave_cache_producer.py',root/'tests/ti2_wave_cache_service_test.cpp',root/'comparison/reference/wave_cache_service_check.cpp',Path(__file__)];before={str(p.relative_to(root)):sha256(p) for p in frozen}
 scratch=None
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed';resource=scratch/'cache-data.bin';resource.write_bytes(recover(memory)[0])
   with seed.open('w') as stream:
    for area,name in enumerate(('P','X','Y')):
     for address,value in memory[name].items():stream.write(f'{area:x} {address:x} {value:x}\n')
    for address,value in memory['EXTERNAL'].items():stream.write(f'0 {address:x} {value:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp';libraries=[libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a'];report['libraries_sha256']={str(p.relative_to(a.original_build)):sha256(p) for p in libraries}
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'];flags+=['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else ['-O2']
   report['shared_headers_sha256']={name:sha256(Path(get_include())/'dsp_lab'/name) for name in ('runtime_memory.hpp','runtime_integer.hpp','runtime_addressing.hpp','words.hpp')};binary=scratch/'original'
   for name,cmd in [('original-build',['c++',*flags,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/wave_cache_service_check.cpp',*libraries,'-lpthread','-o',binary]),('original',[binary,seed])]:
    run=subprocess.run(list(map(str,cmd)),capture_output=True,text=True,timeout=600);report['runs'].append(dict(name=name,command=list(map(str,cmd)),exit=run.returncode,stdout=run.stdout,stderr=run.stderr));print(name,run.returncode,run.stdout[-3000:],run.stderr[-3000:],flush=True);require(run.returncode==0 and not run.stderr,name+' failed')
    if name=='original':
     require(run.stdout.count('MMU based DSP memory setup successful')==1 and 'fallback' not in run.stdout.lower(),'Genuine MMU required');log=scratch/'original.log';log.write_text(run.stdout);report['runs'][-1]['diagnostics']=dict(**diagnostics.check_reference_log(log),mmu_mappings=1)
   native=scratch/'native'
   for name,cmd in [('native-build',['c++',*flags,root/'tests/ti2_wave_cache_service_test.cpp',root/'tests/allocation_probe.cpp','-o',native]),('native-synthetic',[native]),('native-authenticated',[native,resource])]:
    run=subprocess.run(list(map(str,cmd)),capture_output=True,text=True,timeout=600);report['runs'].append(dict(name=name,command=list(map(str,cmd)),exit=run.returncode,stdout=run.stdout,stderr=run.stderr));print(name,run.returncode,run.stdout[-3000:],run.stderr[-3000:],flush=True);require(run.returncode==0 and not run.stderr,name+' failed')
   report['source_stable']=before=={str(p.relative_to(root)):sha256(p) for p in frozen};require(report['source_stable'],'Source changed');report['source_sha256']=before
 finally:
  report['scratch_removed']=scratch is None or not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
