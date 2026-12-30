#!/usr/bin/env python3
"""Qualify exact original Character3 empty construction and native admission."""
import argparse,subprocess,json,importlib.metadata
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_character_vintage3 import recover
from extract_main_graph_plan import recover as graph_rows,resource as graph_resource
from extract_control_receivers import recover as receiver_rows,resource as receiver_resource
from extract_biquad_denominator import FIRMWARE_SHA256

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for n in ('firmware','original-source','original-build','output'):p.add_argument('--'+n,type=Path,required=True)
 p.add_argument('--ubsan',action='store_true');a=p.parse_args();require(not a.output.exists(),'Use a fresh receipt');root=Path(__file__).resolve().parents[1]
 require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware');_,_,memory,origin=extract(a.firmware.read_bytes());recipe=recover(memory)
 # Every authenticated selector/wrapper/port/FINISH word is a fail-closed
 # boundary; changing one cannot silently inherit the empty implementation.
 corruption_checks=0
 for at in [0x57c74,0x57c78,*range(0x5e6b0,0x5e6bb)]:
  saved=memory['EXTERNAL'][at];memory['EXTERNAL'][at]=saved^1
  try:
   try:recover(memory)
   except ValueError:corruption_checks+=1
   else:raise RuntimeError('Unrejected original template corruption')
  finally:memory['EXTERNAL'][at]=saved
 report=dict(**origin,scope='Exact Original Character3 empty constructor/finalizer, receivers, selector, and native MAIN admission; current matching table epoch required',runs=[],dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')),recipe=recipe,corruption_checks=corruption_checks)
 def run(name,cmd,original=False):
  r=subprocess.run([str(x) for x in cmd],capture_output=True,text=True,timeout=240);report['runs'].append(dict(name=name,exit=r.returncode,stdout=r.stdout,stderr=r.stderr,command=[str(x) for x in cmd]));print(name,r.returncode,flush=True)
  require(not r.returncode,'Failed '+name)
  if original:require(r.stdout.count('MMU based DSP memory setup successful')==1 and not r.stderr,'Unqualified MMU or diagnostics')
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed';graph=scratch/'graph.bin';metadata=scratch/'receivers.bin';graph.write_bytes(graph_resource(graph_rows(memory)));metadata.write_bytes(receiver_resource(receiver_rows(memory)))
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,w in memory[name].items():f.write(f'{area:x} {at:x} {w:x}\n')
    for at,w in memory['EXTERNAL'].items():f.write(f'0 {at:x} {w:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp'
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   flags+=['-O2','-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else ['-O2']
   report['sources_sha256']={}
   libraries=[libs/n for n in ('dsp56kEmu/libdsp56kEmu.a','dsp56kBase/libdsp56kBase.a','asmjit/libasmjit.a')];report['libraries_sha256']={str(q.relative_to(a.original_build)):sha256(q) for q in libraries}
   for stem in ('character_vintage3','main_graph_plan'):
    source=root/'comparison/reference'/(stem+'_check.cpp');binary=scratch/stem;report['sources_sha256'][str(source.relative_to(root))]=sha256(source)
    run(stem+'-build',['c++',*flags,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',source,*libraries,'-lpthread','-o',binary]);run(stem+'-original',[binary,seed,*([graph,metadata] if stem=='main_graph_plan' else [])],True)
   for stem in ('ti2_character_vintage3','ti2_character_cabinet','ti2_character_graph','ti2_character_runtime','ti2_word_output'):
    source=root/'tests'/(stem+'_test.cpp');binary=scratch/stem;report['sources_sha256'][str(source.relative_to(root))]=sha256(source)
    run(stem+'-build',['c++',*flags,source,root/'tests/allocation_probe.cpp','-o',binary]);run(stem+'-native',[binary,*([graph] if stem in ('ti2_character_vintage3','ti2_word_output') else [])])
   for name in ('include/virion/ti2_character_vintage3.hpp','include/virion/ti2_word_output_plan.hpp','research/extract_character_vintage3.py','research/check_character_vintage3.py'):report['sources_sha256'][name]=sha256(root/name)
 finally:
  report['scratch_removed']=not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
