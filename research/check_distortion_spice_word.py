#!/usr/bin/env python3
"""Qualify original selectors20–25 nested and outer instruction boundaries."""
import argparse,subprocess,json,importlib.metadata,sys
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_distortion_classic_word import recover,control_resource
from extract_distortion_spice_word import recover as recover_spice
from extract_distortion_spice_resource import resource as spice_bus_resource
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_main_graph_plan import recover as main_graph_rows,resource as main_graph_resource
def main():
 p=argparse.ArgumentParser(description=__doc__)
 for n in ('firmware','original-source','original-build','output'):p.add_argument('--'+n,type=Path,required=True)
 p.add_argument('--ubsan',action='store_true');p.add_argument('--modern-main',action='store_true');p.add_argument('--ordinary-playback',action='store_true')
 sources=p.add_mutually_exclusive_group(required=True);sources.add_argument('--live-context',type=Path);sources.add_argument('--static-loader',action='store_true')
 p.add_argument('--epoch',type=int,default=0);p.add_argument('--core',type=int,choices=(0,1),default=0);a=p.parse_args();require(not a.output.exists(),'Use a fresh receipt');root=Path(__file__).resolve().parents[1]
 if a.modern_main and not a.static_loader:p.error('--modern-main requires the separate --static-loader cohort')
 if a.ordinary_playback and not (a.modern_main and a.static_loader):p.error('--ordinary-playback requires --static-loader --modern-main')
 sys.path.insert(0,str(root/'comparison'));from reference_diagnostics import check_reference_log
 require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware');_,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=recover(memory)
 report=dict(**origin,scope='Spice56C09 nested instruction boundaries; explicit resources and controls; no automatic/full-preset claim',runs=[],dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
 cache=a.original_build/'CMakeCache.txt';require(cache.is_file(),'Reference build must retain CMakeCache provenance');cache_text=cache.read_text()
 require('DSP56K_FORCE_INTERPRETER:BOOL=ON' in cache_text and 'DSP56300_DEBUGGER:BOOL=OFF' in cache_text,'Require matching FORCE_INTERPRETER/DEBUGGER=0 archives')
 report['reference_backend']='matching_FORCE_INTERPRETER';report['reference_cache_sha256']=sha256(cache)
 report['cohort']='static-modern-main-playback-v1' if a.ordinary_playback else 'static-modern-main-stream-v1' if a.modern_main else 'static-loader-stream-v1' if a.static_loader else 'live-epoch-stream-v1'
 report['cohort_policy']=dict(seed=720072,frames=64,modern_main=a.modern_main,retained_vectors=6144 if a.modern_main else 24576,legacy_rng_unchanged=not a.modern_main,maximum_word_error=0,fitted_gain=False,fitted_delay=False)
 if a.modern_main:require(memory['EXTERNAL'][0x5b8a5]==0x5b8ab and [memory['EXTERNAL'][0x56533+i] for i in range(3)]==[0x5b8a5,0x56521,0x1fa8],'Unknown modern MAIN copy descriptor/body')
 def run(name,cmd,original=False):
  r=subprocess.run([str(x) for x in cmd],capture_output=True,text=True,timeout=240);report['runs'].append(dict(name=name,exit=r.returncode,stdout=r.stdout,stderr=r.stderr,command=[str(x) for x in cmd]));print(name,r.returncode,flush=True)
  if r.returncode:raise RuntimeError(name)
  if original and (r.stdout.count('MMU based DSP memory setup successful')!=1 or r.stderr):raise RuntimeError('Unqualified MMU/diagnostics')
  if original:
   log=scratch/'diagnostics.log';log.write_text(r.stdout+r.stderr);diagnostics=check_reference_log(log);notices=[line.strip() for line in r.stdout.splitlines() if 'mmu' in line.lower() or 'fallback' in line.lower()];require(notices==['MemoryBuffer@213: MMU based DSP memory setup successful'] and 'Entering DEBUG mode' not in r.stdout and diagnostics['emulator_faults']==0,'Unqualified original execution');diagnostics['mmu_mappings']=1;report['runs'][-1]['diagnostics']=diagnostics
 try:
  with audio_workspace() as scratch:
   resource=scratch/'classic.bin';resource.write_bytes(payload);seed=scratch/'seed';controls=scratch/'controls.bin';controls.write_bytes(control_resource(memory))
   spice=scratch/'spice.bin';spicePayload,spiceRecipe=recover_spice(memory,a.live_context,a.epoch,a.core);spice.write_bytes(spicePayload);report['spice_recipe']=spiceRecipe;report['spice_resource_sha256']=sha256(spice)
   if a.static_loader:require(spiceRecipe['unknown']==0,'Static stream cohort requires every original neighborhood word')
   if a.ordinary_playback:
    bus=scratch/'spice-bus.bin';bus_payload,bus_recipe=spice_bus_resource(memory);bus.write_bytes(bus_payload);report['bus_resource_sha256']=sha256(bus);report['bus_recipe']=bus_recipe;content=scratch/'Content';content.mkdir();(content/'ti2-distortion-spice.bin').write_bytes(bus_payload)
   graph=scratch/'main-graph.bin';graph.write_bytes(main_graph_resource(main_graph_rows(memory)))
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,w in memory[name].items():f.write(f'{area:x} {at:x} {w:x}\n')
    for at,w in memory['EXTERNAL'].items():f.write(f'0 {at:x} {w:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp'
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   extra=['-O2','-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else ['-O2'];source=root/'comparison/reference/distortion_spice_word_check.cpp';binary=scratch/'check'
   report['libraries_sha256']={str(q.relative_to(a.original_build)):sha256(q) for q in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
   run('original-build',['c++',*flags,*extra,'-DDSP56K_FORCE_INTERPRETER','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',source,libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary])
   report['source_sha256']=sha256(source);report['binary_sha256']=sha256(binary);report['resource_sha256']=sha256(resource);report['recipe']=recipe
   report['driver_sha256']=sha256(Path(__file__));report['extractor_sha256']=sha256(root/'research/extract_distortion_spice_word.py');report['controls_sha256']=sha256(controls);report['headers_sha256']={n:sha256(root/'include/virion'/n) for n in ('ti2_distortion_spice_word.hpp','ti2_distortion_spice_graph.hpp','ti2_distortion_spice_stream.hpp','ti2_distortion_spice_resource.hpp','ti2_distortion_spice_runtime.hpp','effects.hpp','engine.hpp','extended_effects.hpp','ti2_distortion.hpp','ti2_distortion_common_word.hpp','ti2_distortion_classic_word.hpp','ti2_distortion_classic_controls.hpp','ti2_distortion_classic_graph.hpp','ti2_word_output_resources.hpp','ti2_word_output_runtime.hpp','ti2_word_output_plan.hpp')}
   run('original-test',[binary,seed,controls,spice,*(['--modern-main'] if a.modern_main else [])],True)


   for stem in (*(['ti2_distortion_spice_runtime'] if a.ordinary_playback else []),'ti2_distortion_spice_stream','ti2_control_distortion_spice','ti2_word_output','ti2_distortion_classic_word','ti2_distortion_classic_graph'):
    native=scratch/stem;source=root/'tests'/(stem+'_test.cpp');report.setdefault('native_sources_sha256',{})[stem]=sha256(source);run(stem+'-build',['c++',*flags,*extra,source,root/'tests/allocation_probe.cpp','-o',native]);args=[bus,content] if stem=='ti2_distortion_spice_runtime' else [spice,controls] if stem=='ti2_distortion_spice_stream' else [spice,controls,graph] if stem=='ti2_control_distortion_spice' else [graph] if stem=='ti2_word_output' else [resource] if stem=='ti2_distortion_classic_word' else [resource,controls,graph];run(stem+'-test',[native,*args])
    if stem in ('ti2_control_distortion_spice','ti2_distortion_spice_stream'):run(stem+'-synthetic-contract-test',[native])

 finally:
  report['scratch_removed']=not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
