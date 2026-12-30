#!/usr/bin/env python3
"""Qualify literal TI2 source wrapper bindings and nested finalization."""
import argparse,subprocess,importlib.util,importlib.metadata,json
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_source_bindings import recover,FIRMWARE_SHA256

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('firmware','original-source','original-build','output'):p.add_argument('--'+name,type=Path,required=True)
 p.add_argument('--ubsan',action='store_true');a=p.parse_args();root=Path(__file__).resolve().parents[1]
 require(not a.output.exists(),'Use a fresh receipt');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware');_,_,memory,origin=extract(a.firmware.read_bytes());payload,resourceMetadata=recover(memory)
 sources=[root/name for name in ('include/virion/ti2_source_bindings.hpp','include/virion/ti2_source_binding_resources.hpp','research/extract_source_bindings.py','research/check_source_bindings.py','comparison/reference/source_bindings_check.cpp','tests/ti2_source_bindings_test.cpp')];initial={str(path.relative_to(root)):sha256(path) for path in sources}
 spec=importlib.util.spec_from_file_location('virion_reference_diagnostics',root/'comparison/reference_diagnostics.py');diagnostics=importlib.util.module_from_spec(spec);spec.loader.exec_module(diagnostics)
 receipt=dict(**origin,scope='Original P57DA5/P57DC4 nested source binding/finalization and all model0–7 wrapper prologues; full54C07 descriptor dispatch, liveness/physical buffer allocation, decoded-wave bootstrap, scheduler and normal renderer remain separate',cases=15360,ubsan=a.ubsan,runs=[],resource_metadata=resourceMetadata,dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')));scratch=None
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed';resource=scratch/'source-bindings.bin';resource.write_bytes(payload)
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,value in memory[name].items():f.write(f'{area:x} {at:x} {value:x}\n')
    for at,value in memory['EXTERNAL'].items():f.write(f'0 {at:x} {value:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp';binary=scratch/'original';native=scratch/'native'
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']+(['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else ['-O2'])
   def run(name,cmd,original=False):
    r=subprocess.run(list(map(str,cmd)),capture_output=True,text=True,timeout=300);item=dict(name=name,exit=r.returncode,stdout=r.stdout,stderr=r.stderr,command=list(map(str,cmd)));receipt['runs'].append(item);print(name,r.returncode,r.stdout,r.stderr,flush=True);require(r.returncode==0 and not r.stderr,name+' failed')
    if original:
     log=scratch/'original.log';log.write_text(r.stdout);require(r.stdout.count('MMU based DSP memory setup successful')==1,'Genuine MMU required');item['diagnostics']=dict(**diagnostics.check_reference_log(log),mmu_mappings=1)
   run('original-build',['c++',*flags,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/source_bindings_check.cpp',libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary])
   receipt['original_binary_sha256']=sha256(binary);run('original',[binary,seed,resource],True)
   run('native-build',['c++',*flags,root/'tests/ti2_source_bindings_test.cpp',root/'tests/allocation_probe.cpp','-o',native]);run('native-contract',[native]);run('native-private-resource',[native,resource])
   receipt['resource_sha256']=sha256(resource);receipt['seed_sha256']=sha256(seed);receipt['native_binary_sha256']=sha256(native);receipt['source_sha256']=initial;receipt['source_stable']=initial=={str(path.relative_to(root)):sha256(path) for path in sources};require(receipt['source_stable'],'Source changed during qualification')
   receipt['original_library_sha256']={str(path.relative_to(a.original_build)):sha256(path) for path in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')};receipt['shared_header_sha256']={name:sha256(Path(get_include())/'dsp_lab'/name) for name in ('runtime_memory.hpp','words.hpp')};receipt['compiler']=subprocess.run(['c++','--version'],capture_output=True,text=True,check=True).stdout
 finally:
  receipt['scratch_removed']=scratch is None or not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,receipt)
if __name__=='__main__':main()
