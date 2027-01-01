#!/usr/bin/env python3
"""Qualify original TI2 56BD5 distortion reducers/filters and native admission."""
import argparse,subprocess,json,importlib.metadata,sys
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_distortion_rate_word import recover
from extract_distortion_rate_resource import resource as modern_resource
from extract_distortion_legacy_rate_resource import resource as legacy_resource
from extract_distortion_classic_word import recover as classic_resource,control_resource
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_main_graph_plan import recover as graph_rows,resource as graph_resource

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('firmware','original-source','original-build','output'):p.add_argument('--'+name,type=Path,required=True)
 p.add_argument('--legacy-main',action='store_true');p.add_argument('--legacy-rate-context',type=Path)
 p.add_argument('--ubsan',action='store_true');p.add_argument('--modern-main',action='store_true',help='append the standard 48kHz MAIN offset/control context');a=p.parse_args();require(not a.output.exists(),'Use fresh receipt');root=Path(__file__).resolve().parents[1]
 sys.path.insert(0,str(root/'comparison'));from reference_diagnostics import check_reference_log
 require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware');_,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=recover(memory)
 if a.legacy_main and (a.modern_main or not a.legacy_rate_context):p.error('--legacy-main requires --legacy-rate-context and excludes --modern-main')
 if a.modern_main:require(memory['EXTERNAL'][0x5b8a5]==0x5b8ab and [memory['EXTERNAL'][0x56533+i] for i in range(3)]==[0x5b8a5,0x56521,0x1fa8],'Unknown modern MAIN offset producer')
 report=dict(**origin,recipe=recipe,runs=[],scope='56BD5 selectors8–11/18–19 explicit word components; full preset/device acceptance excluded',dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
 cache=a.original_build/'CMakeCache.txt'
 require(cache.is_file(),'Reference build must retain its CMakeCache provenance')
 cache_text=cache.read_text()
 require('DSP56K_FORCE_INTERPRETER:BOOL=ON' in cache_text and 'DSP56300_DEBUGGER:BOOL=OFF' in cache_text,
         'Require the qualified FORCE_INTERPRETER, DEBUGGER=0 archive cohort')
 report['reference_backend']='matching_FORCE_INTERPRETER';report['reference_cache_sha256']=sha256(cache)
 report['cohort_policy']=dict(seed=710071,frames=64,original_rng_prefix_preserved=True,modern_main_appended_vectors=2048 if a.modern_main else 0,legacy_main_appended_vectors=4096 if a.legacy_main else 0,maximum_word_error=0,fitted_gain=False,fitted_delay=False)
 def run(name,cmd,original=False):
  result=subprocess.run([str(x) for x in cmd],capture_output=True,text=True,timeout=240);entry=dict(name=name,command=[str(x) for x in cmd],exit=result.returncode,stdout=result.stdout,stderr=result.stderr);report['runs'].append(entry);print(name,result.returncode,flush=True)
  require(result.returncode==0,name+': '+result.stdout+result.stderr)
  if original:
   log=scratch/'diagnostics.log';log.write_text(result.stdout+result.stderr);entry['diagnostics']=check_reference_log(log);require(result.stdout.count('MMU based DSP memory setup successful')==1 and not result.stderr and 'Entering DEBUG mode' not in result.stdout and entry['diagnostics']['emulator_faults']==0,'Unqualified original run');entry['diagnostics']['mmu_mappings']=1
 try:
  with audio_workspace() as scratch:
   resource=scratch/'rate.bin';resource.write_bytes(payload);controls=scratch/'controls.bin';controls.write_bytes(control_resource(memory));classic=scratch/'classic.bin';classic.write_bytes(classic_resource(memory)[0]);graph=scratch/'graph.bin';graph.write_bytes(graph_resource(graph_rows(memory)));seed=scratch/'seed'
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,word in memory[name].items():f.write(f'{area:x} {at:x} {word:x}\n')
    for at,word in memory['EXTERNAL'].items():f.write(f'0 {at:x} {word:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp'
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1','-O2']
   if a.ubsan:flags+=['-fsanitize=undefined','-fno-sanitize-recover=all']
   source=root/'comparison/reference/distortion_rate_word_check.cpp';binary=scratch/'check';report['source_sha256']=sha256(source);report['libraries_sha256']={str(x):sha256(x) for x in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
   run('original-build',['c++',*flags,'-DDSP56K_FORCE_INTERPRETER','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',source,libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary]);report['binary_sha256']=sha256(binary);report['resource_sha256']=sha256(resource);report['controls_sha256']=sha256(controls)
   if a.legacy_main:
    legacy_bundle=scratch/'legacy-bus.bin';legacy_payload,legacy_recipe=legacy_resource(memory,json.loads(a.legacy_rate_context.read_text()));legacy_bundle.write_bytes(legacy_payload);report['legacy_bus_recipe']=legacy_recipe;report['legacy_bus_resource_sha256']=sha256(legacy_bundle);report['legacy_rate_context_sha256']=sha256(a.legacy_rate_context)
   run('original-test',[binary,seed,resource,controls,*(['--legacy-main',legacy_bundle] if a.legacy_main else ['--modern-main'] if a.modern_main else [])],True)
   source=root/'tests/ti2_distortion_rate_test.cpp';report['native_source_sha256']=sha256(source);native=scratch/'native';run('native-build',['c++',*flags,source,root/'tests/allocation_probe.cpp','-o',native]);run('native-synthetic',[native]);run('native-original-resources',[native,resource,controls,classic,graph])
   source=root/'tests/ti2_distortion_rate_stream_test.cpp';report['stream_source_sha256']=sha256(source);native=scratch/'stream';run('stream-build',['c++',*flags,source,root/'tests/allocation_probe.cpp','-o',native]);run('stream-synthetic',[native]);run('stream-original-resources',[native,resource,controls])
   source=root/'tests/ti2_distortion_legacy_rate_stream_test.cpp';report['legacy_stream_source_sha256']=sha256(source);native=scratch/'legacy-stream';run('legacy-stream-build',['c++',*flags,source,root/'tests/allocation_probe.cpp','-o',native]);run('legacy-stream-synthetic',[native]);run('legacy-stream-original-resources',[native,resource])
   if a.legacy_main:
    source=root/'tests/ti2_distortion_legacy_rate_runtime_test.cpp';report['legacy_runtime_source_sha256']=sha256(source);native=scratch/'legacy-runtime';run('legacy-runtime-build',['c++',*flags,source,root/'tests/allocation_probe.cpp','-o',native]);run('legacy-runtime-synthetic',[native]);run('legacy-runtime-original-resources',[native,legacy_bundle])
   if a.modern_main:
    bundle=scratch/'modern-bus.bin';payload,bus_recipe=modern_resource(memory);bundle.write_bytes(payload);report['bus_recipe']=bus_recipe;report['bus_resource_sha256']=sha256(bundle)
    source=root/'tests/ti2_distortion_rate_runtime_test.cpp';report['runtime_source_sha256']=sha256(source);native=scratch/'runtime';run('runtime-build',['c++',*flags,source,root/'tests/allocation_probe.cpp','-o',native]);run('runtime-synthetic',[native]);run('runtime-original-resources',[native,bundle])
   for stem in ('ti2_distortion_common_graph','ti2_distortion_classic_word','ti2_distortion_classic_graph','ti2_word_output','ti2_analog_boost_word','ti2_character_cabinet','ti2_character_widener'):
    source=root/'tests'/(stem+'_test.cpp');native=scratch/stem;report.setdefault('regression_source_sha256',{})[stem]=sha256(source);run(stem+'-build',['c++',*flags,source,root/'tests/allocation_probe.cpp','-o',native]);run(stem+'-test',[native,*([graph] if stem=='ti2_word_output' else [])])
   report['headers_sha256']={str(x.relative_to(root)):sha256(x) for x in sorted((root/'include/virion').glob('ti2_distortion_*.hpp'))};report['driver_sha256']=sha256(Path(__file__));report['extractor_sha256']=sha256(root/'research/extract_distortion_rate_word.py')
 finally:
  report['scratch_removed']=not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
