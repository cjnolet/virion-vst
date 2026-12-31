#!/usr/bin/env python3
"""Exact original Character8 Speaker Cabinet graph/control/history qualification."""
import argparse,subprocess,json,importlib.metadata
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_character_cabinet import recover
from extract_main_graph_plan import recover as main_graph_rows,resource as main_graph_resource
from extract_biquad_denominator import FIRMWARE_SHA256

def main():
 p=argparse.ArgumentParser(description=__doc__)
 inputs=p.add_mutually_exclusive_group(required=True)
 inputs.add_argument('--firmware',type=Path);inputs.add_argument('--command-words',type=Path)
 for n in ('original-source','original-build','output'):p.add_argument('--'+n,type=Path,required=True)
 p.add_argument('--dsp-include',type=Path)
 p.add_argument('--ubsan',action='store_true');p.add_argument('--live-context-directory',type=Path);a=p.parse_args();require(not a.output.exists(),'Use a fresh output receipt');root=Path(__file__).resolve().parents[1]
 if a.command_words:
  from reconstruct_dsp import reconstruct
  require(sha256(a.command_words)=='1fd456eb3d3f6f9ec3048a68886a84ac1f98a4ef68a9beabbccb36af06f3ae13','Unexpected decoded TI2 firmware')
  _,memory=reconstruct([int(word,16) for word in a.command_words.read_text().split()])
  origin=dict(command_words_sha256=sha256(a.command_words),firmware_sha256=FIRMWARE_SHA256)
 else:
  require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
  _,_,memory,origin=extract(a.firmware.read_bytes())
 payload,recipe=recover(memory)
 report=dict(**origin,scope='Original Character8 Speaker Cabinet controls,2 parallel bandpasses,scaled gain and retained alias histories; not complete Single playback',runs=[],dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
 def run(name,cmd,original=False):
  r=subprocess.run([str(x) for x in cmd],capture_output=True,text=True,timeout=240);report['runs'].append(dict(name=name,exit=r.returncode,stdout=r.stdout,stderr=r.stderr,command=[str(x) for x in cmd]));print(name,r.returncode,flush=True)
  if r.returncode:raise RuntimeError(name)
  if original and (r.stdout.count('MMU based DSP memory setup successful')!=1 or r.stderr):raise RuntimeError('Unqualified MMU/diagnostics')
 try:
  with audio_workspace() as scratch:
   resource=scratch/'cabinet.bin';resource.write_bytes(payload);seed=scratch/'seed';plan=scratch/'plan'
   main_graph=scratch/'main-graph.bin';main_graph.write_bytes(main_graph_resource(main_graph_rows(memory)))
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,w in memory[name].items():f.write(f'{area:x} {at:x} {w:x}\n')
    for at,w in memory['EXTERNAL'].items():f.write(f'0 {at:x} {w:x}\n')
   buffers={0x5df8c:0x72000,0x5df8d:0x72200,0x5df8e:0x73000,0x5df8f:0x73200,0x5dfa4:0x72400,0x5dfa7:0x72600}
   bindings={}
   def resolve(v):
    if v<0x800000:return v
    identity=v&0x7ffff
    if identity in buffers:return buffers[identity]
    if identity not in bindings:bindings[identity]=0x76000+len(bindings)
    return bindings[identity]
   plan.write_text(''.join(f'{n["descriptor"]:x} '+ ' '.join(f'{resolve(v):x}' for v in n['args'])+'\n' for n in recipe['nodes']))
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp'
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(a.dsp_include or get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   extra=['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else ['-O2'];source=root/'comparison/reference/character_cabinet_check.cpp';binary=scratch/'check'
   report['libraries_sha256']={str(q.relative_to(a.original_build)):sha256(q) for q in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
   run('original-build',['c++',*flags,*extra,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',source,libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary])
   report['source_sha256']=sha256(source);report['binary_sha256']=sha256(binary);report['resource_sha256']=sha256(resource)
   report['driver_sha256']=sha256(Path(__file__));report['extractor_sha256']=sha256(root/'research/extract_character_cabinet.py')
   if a.live_context_directory:
    report['live_context_sha256']={};count=0
    for rate,offset in ((44100,0),(48000,4)):
     path=a.live_context_directory/f'context-{rate}.json';data=json.loads(path.read_text());report['live_context_sha256'][str(rate)]=sha256(path)
     require(data['firmware_sha256']==origin['firmware_sha256'],'Mismatched live firmware')
     for epoch in data['snapshots']:
      for core in epoch['cores']:
       require(core['y43']==memory['EXTERNAL'][0x4f059+offset],'Actual rate context mismatch');count+=1
    report['actual_rate_contexts']=count
   report['headers_sha256']={n:sha256(root/'include/virion'/n) for n in ('ti2_character_cabinet.hpp','ti2_filterbank_vowel.hpp','ti2_character_graph.hpp')}
   run('original-test',[binary,seed,resource,plan],original=True)
   report['native_sources_sha256']={}
   for stem in ('ti2_character_cabinet','ti2_character_graph','ti2_character_runtime','ti2_filterbank_vowel','ti2_filterbank_ring','ti2_filterbank_frequency_shift','ti2_analog_boost_word','ti2_word_output'):
    native=scratch/stem;cpp=root/'tests'/(stem+'_test.cpp');report['native_sources_sha256'][stem]=sha256(cpp)
    run(stem+'-build',['c++',*flags,*extra,cpp,root/'tests/allocation_probe.cpp','-o',native])
    run(stem+'-test',[native,*([resource,main_graph] if stem=='ti2_character_cabinet' else [main_graph] if stem=='ti2_word_output' else [])])
 finally:
  report['scratch_removed']=not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
