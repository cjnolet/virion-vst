#!/usr/bin/env python3
"""Exact TI2 MAIN and effect-wrapper constructor catalog qualification."""
import argparse,importlib.metadata,importlib.util,json,subprocess
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256,write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract,require
from extract_source_bindings import recover,FIRMWARE_SHA256

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('firmware','original-source','original-build','output'):p.add_argument('--'+name,type=Path,required=True)
 p.add_argument('--force-interpreter',action='store_true');p.add_argument('--ubsan',action='store_true');a=p.parse_args();root=Path(__file__).resolve().parents[1]
 require(not a.output.exists(),'Use a fresh receipt');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware');_,_,memory,origin=extract(a.firmware.read_bytes());resource,metadata=recover(memory)
 files=[root/name for name in ('include/virion/ti2_descriptor_compiler.hpp','include/virion/ti2_source_bindings.hpp','include/virion/ti2_source_binding_resources.hpp','include/virion/ti2_program_code_relocation.hpp','include/virion/ti2_resource_completion.hpp','comparison/reference/constructor_catalog_check.cpp','tests/ti2_constructor_catalog_test.cpp','research/check_constructor_catalog.py')];initial={str(path.relative_to(root)):sha256(path) for path in files}
 spec=importlib.util.spec_from_file_location('virion_reference_diagnostics',root/'comparison/reference_diagnostics.py');diagnostics=importlib.util.module_from_spec(spec);spec.loader.exec_module(diagnostics)
 report=dict(**origin,scope='Original94 constructor alias calls,58 direct/nested wrappers,all seven actual MAIN tables plus nested56B54,current reduced bounds,54D51/56/61/73 conditionals,5CB68/6D/72 flags,actualY17 fixed-runtime5B281 constructor,complete56525 root and56523/56576/565BA fragments; already-relocated descriptors. Existing compiler gate separately qualifies relocation and32 source constructors. Not complete rendering/device parity',ubsan=a.ubsan,runs=[],source_binding_resource=metadata,dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')));scratch=None
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed';privateResource=scratch/'bindings.bin';privateResource.write_bytes(resource)
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,value in memory[name].items():f.write(f'{area:x} {at:x} {value:x}\n')
    for at,value in memory['EXTERNAL'].items():f.write(f'0 {at:x} {value:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp';binary=scratch/'original';native=scratch/'native'
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']+(['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else ['-O2'])
   if a.force_interpreter:
    flags+=['-DDSP56K_FORCE_INTERPRETER']
    provenance=a.original_build/'provenance.json';backend=json.loads(provenance.read_text())
    libraries=[libs/name for name in ('dsp56kEmu/libdsp56kEmu.a','dsp56kBase/libdsp56kBase.a','asmjit/libasmjit.a')]
    require(backend['source_stable'] and backend['mode_probe']['stdout']=='PASS g_useJIT=false FORCE_INTERPRETER\n' and backend['libraries_sha256']=={str(path.relative_to(a.original_build)):sha256(path) for path in libraries},'Unqualified reference archives')
    require(all((cpu/name).is_file() and sha256(cpu/name)==wanted for name,wanted in backend['source_sha256'].items()),'Reference source/header mismatch')
    report['reference_provenance_sha256']=sha256(provenance)
   def run(name,cmd,original=False):
    r=subprocess.run(list(map(str,cmd)),capture_output=True,text=True,timeout=300);item=dict(name=name,command=list(map(str,cmd)),exit=r.returncode,stdout=r.stdout,stderr=r.stderr);report['runs'].append(item);print(name,r.returncode,r.stdout,r.stderr,flush=True);require(r.returncode==0 and not r.stderr,name+' failed')
    if original:
     log=scratch/'original.log';log.write_text(r.stdout);require(r.stdout.count('MMU based DSP memory setup successful')==1 and 'Entering DEBUG' not in r.stdout and 'Configured multiple-wrap-around' not in r.stdout,'Genuine MMU, no DEBUG and valid addressing diagnostics required');item['diagnostics']=dict(**diagnostics.check_reference_log(log),mmu_mappings=1)
   run('original-build',['c++',*flags,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/constructor_catalog_check.cpp',libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary]);report['original_binary_sha256']=sha256(binary);run('original',[binary,seed,privateResource],True)
   run('native-build',['c++',*flags,root/'tests/ti2_constructor_catalog_test.cpp',root/'tests/allocation_probe.cpp','-o',native]);report['native_binary_sha256']=sha256(native);run('native-contract',[native]);run('native-private-resource',[native,privateResource])
   # Retain the binding producer's native contract under this final composition.
   binding=scratch/'source-bindings';run('binding-native-build',['c++',*flags,root/'tests/ti2_source_bindings_test.cpp',root/'tests/allocation_probe.cpp','-o',binding]);run('binding-native',[binding,privateResource])
   report['seed_sha256']=sha256(seed);report['resource_sha256']=sha256(privateResource);report['source_sha256']=initial;report['source_stable']=initial=={str(path.relative_to(root)):sha256(path) for path in files};require(report['source_stable'],'Maintained source changed during qualification');report['shared_headers_sha256']={name:sha256(Path(get_include())/'dsp_lab'/name) for name in ('runtime_memory.hpp','runtime_integer.hpp','words.hpp')};report['compiler']=subprocess.run(['c++','--version'],capture_output=True,text=True,check=True).stdout;report['original_library_sha256']={str(path.relative_to(a.original_build)):sha256(path) for path in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
 finally:
  report['scratch_removed']=scratch is None or not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
