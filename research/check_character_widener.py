#!/usr/bin/env python3
"""Compare original Widener scalar graph, stereo vectors and retained state exactly."""
import argparse,json,subprocess,importlib.metadata
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_character_widener import recover
from extract_biquad_denominator import FIRMWARE_SHA256

def main():
 p=argparse.ArgumentParser(description=__doc__)
 inputs=p.add_mutually_exclusive_group(required=True)
 inputs.add_argument('--firmware',type=Path);inputs.add_argument('--command-words',type=Path)
 for n in ('original-source','original-build','output'):p.add_argument('--'+n,type=Path,required=True)
 p.add_argument('--dsp-include',type=Path)
 p.add_argument('--ubsan',action='store_true');a=p.parse_args();root=Path(__file__).resolve().parents[1]
 if a.command_words:
  from reconstruct_dsp import reconstruct
  require(sha256(a.command_words)=='1fd456eb3d3f6f9ec3048a68886a84ac1f98a4ef68a9beabbccb36af06f3ae13','Unexpected decoded TI2 firmware')
  _,memory=reconstruct([int(word,16) for word in a.command_words.read_text().split()])
  origin=dict(command_words_sha256=sha256(a.command_words),firmware_sha256=FIRMWARE_SHA256)
 else:
  require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
  _,_,memory,origin=extract(a.firmware.read_bytes())
 payload,recipe=recover(memory)
 report=dict(**origin,scope='Original Widener3 control/coefficient/audio components with explicit buffer alias policy; not full Single playback',runs=[],dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
 report['corrupt_graph_rejections']=0
 for address in (0x57c7c,0x5df3a,0x5df3e,0x5df40,0x5df5b,0x5df81):
  modified=dict(memory);modified['EXTERNAL']=dict(memory['EXTERNAL']);modified['EXTERNAL'][address]^=1
  try:recover(modified)
  except (KeyError,ValueError):report['corrupt_graph_rejections']+=1
  else:raise RuntimeError('Corrupt original graph accepted')
 del modified
 def run(name,command,original=False):
  r=subprocess.run([str(x) for x in command],capture_output=True,text=True,timeout=240)
  report['runs'].append(dict(name=name,command=[str(x) for x in command],exit=r.returncode,stdout=r.stdout,stderr=r.stderr));print(name,r.returncode,flush=True)
  if r.returncode:raise RuntimeError(name)
  if original and (r.stdout.count('MMU based DSP memory setup successful')!=1 or r.stderr):raise RuntimeError('Unqualified MMU/diagnostics')
 try:
  with audio_workspace() as scratch:
   resource=scratch/'character_widener.bin';resource.write_bytes(payload);seed=scratch/'seed';plan=scratch/'plan'
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,w in memory[name].items():f.write(f'{area:x} {at:x} {w:x}\n')
    for at,w in memory['EXTERNAL'].items():f.write(f'0 {at:x} {w:x}\n')
   buffers={0x5df3a:0x72000,0x5df3b:0x72200,0x5df3e:0x72400,0x5df57:0x72500,0x5df3c:0x72600,0x5df3d:0x72800}
   bindings={};lines=[]
   def resolve(pointer):
    if pointer<0x800000:return pointer
    identity=pointer&0x7ffff
    if identity in buffers:return buffers[identity]
    if identity not in bindings:bindings[identity]=0x73000+len(bindings)
    return bindings[identity]
   for n in recipe['nodes']:
    args=n['args']
    lines.append(f'{n["descriptor"]:x} '+' '.join(f'{resolve(v):x}' for v in args))
   plan.write_text('\n'.join(lines)+'\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp'
   report['libraries_sha256']={str(q.relative_to(a.original_build)):sha256(q) for q in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(a.dsp_include or get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   extra=['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else ['-O2']
   source=root/'comparison/reference/character_widener_check.cpp';binary=scratch/'check'
   run('original-build',['c++',*flags,*extra,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',source,libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary])
   report['source_sha256']=sha256(source);report['binary_sha256']=sha256(binary);report['resource_sha256']=sha256(resource)
   report['headers_sha256']={n:sha256(root/'include/virion'/n) for n in ('ti2_character_widener.hpp','ti2_character_graph.hpp','ti2_word_output_resources.hpp','ti2_word_output_runtime.hpp','ti2_word_output_plan.hpp')}
   run('original-test',[binary,seed,resource,plan],original=True)
   report['native_sources_sha256']={}
   for stem in ('ti2_character_widener','ti2_character_graph','ti2_character_runtime','ti2_word_output','ti2_analog_boost_word','ti2_filterbank_ring','ti2_filterbank_frequency_shift','ti2_filterbank_vowel'):
    cpp=root/'tests'/(stem+'_test.cpp');native=scratch/stem;report['native_sources_sha256'][stem]=sha256(cpp)
    run(stem+'-build',['c++',*flags,*extra,cpp,root/'tests/allocation_probe.cpp','-o',native])
    run(stem+'-test',[native,*([resource] if stem=='ti2_character_widener' else [])])
   report['driver_sha256']=sha256(Path(__file__));report['extractor_sha256']=sha256(root/'research/extract_character_widener.py')
 finally:
  report['scratch_removed']=not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
