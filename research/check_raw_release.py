#!/usr/bin/env python3
"""Qualify actual canonical TI2 loader/startup stages."""
import argparse,subprocess,importlib.util,importlib.metadata,json
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import require
from extract_canonical_startup import recover
from extract_biquad_denominator import FIRMWARE_SHA256

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for key in ('firmware','original-source','original-build','output'):p.add_argument('--'+key,type=Path,required=True)
 p.add_argument('--ubsan',action='store_true');a=p.parse_args();require(not a.output.exists(),'Use fresh receipt');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware');root=Path(__file__).resolve().parents[1];stores,resource,origin=recover(a.firmware.read_bytes())
 files=[root/x for x in ('include/virion/ti2_canonical_memory.hpp','include/virion/ti2_canonical_startup.hpp','comparison/reference/raw_release_check.cpp','research/check_raw_release.py','include/virion/ti2_canonical_resources.hpp','include/virion/ti2_canonical_cache_resources.hpp','tests/ti2_canonical_cache_resources_test.cpp','include/virion/ti2_canonical_resource_release.hpp','include/virion/ti2_canonical_bus.hpp','include/virion/ti2_canonical_linked_shrink.hpp','include/virion/ti2_canonical_registers.hpp','research/extract_canonical_startup.py')];initial={str(x.relative_to(root)):sha256(x)for x in files};origin.pop('scope',None);report=dict(**origin,scope='Exact P53BDC raw-range release, full canonical R/N/M/data/accumulator return, resource RAM agreement and actual DMA registers/pending event; genuine DMA arm remains distinct from completion',ubsan=a.ubsan,runs=[],source_sha256=initial,dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')));scratch=None
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed'
   with seed.open('w')as f:
    for area,at,value in stores:f.write(f'{(1,2,0)[area]:x} {at:x} {value:x}\n')
   resource_path=scratch/'loader.vbcs';resource_path.write_bytes(resource)
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp';binary=scratch/'original';flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']+(['-O1','-fsanitize=undefined','-fno-sanitize-recover=all']if a.ubsan else['-O2'])
   def run(name,cmd,original=False):
    r=subprocess.run(list(map(str,cmd)),capture_output=True,text=True,timeout=300);report['runs'].append(dict(name=name,command=list(map(str,cmd)),exit=r.returncode,stdout=r.stdout,stderr=r.stderr));print(name,r.returncode,r.stdout,r.stderr,flush=True);require(r.returncode==0 and not r.stderr,name+' failed')
    if original:
     spec=importlib.util.spec_from_file_location('diagnostics',root/'comparison/reference_diagnostics.py');d=importlib.util.module_from_spec(spec);spec.loader.exec_module(d);log=scratch/'original.log';log.write_text(r.stdout);require(r.stdout.count('MMU based DSP memory setup successful')==32,'Genuine MMU required');report['runs'][-1]['diagnostics']=d.check_reference_log(log)
   run('original-build',['c++',*flags,'-DNDEBUG','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/raw_release_check.cpp',libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary]);run('original',[binary,seed,resource_path],True)
   report['original_binary_sha256']=sha256(binary);report['seed_sha256']=sha256(seed);report['compiler']=subprocess.run(['c++','--version'],capture_output=True,text=True,check=True).stdout;report['original_library_sha256']={str(path.relative_to(a.original_build)):sha256(path)for path in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
   report['source_stable']=initial=={str(x.relative_to(root)):sha256(x)for x in files};require(report['source_stable'],'Source changed');report['shared_header_sha256']={name:sha256(Path(get_include())/'dsp_lab'/name)for name in ('runtime_memory.hpp','runtime_integer.hpp','words.hpp')}
 finally:
  report['scratch_removed']=scratch is None or not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
