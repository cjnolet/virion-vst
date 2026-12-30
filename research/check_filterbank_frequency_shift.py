#!/usr/bin/env python3
"""Exact original Frequency Shifter2 graph/control/history qualification."""
import argparse,subprocess,json,importlib.metadata
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_filterbank_frequency_shift import recover
from extract_main_graph_plan import recover as main_graph_rows,resource as main_graph_resource
from extract_biquad_denominator import FIRMWARE_SHA256

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for n in ('firmware','original-source','original-build','output'):p.add_argument('--'+n,type=Path,required=True)
 p.add_argument('--ubsan',action='store_true');p.add_argument('--live-context-directory',type=Path);a=p.parse_args();require(not a.output.exists(),'Use a fresh output receipt');root=Path(__file__).resolve().parents[1]
 require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware');_,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=recover(memory)
 report=dict(**origin,scope='Original Frequency Shifter2 controls,10 coefficient/20 allpass stages, shared oscillators and explicit alias histories; not complete Single playback',runs=[],dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
 def run(name,cmd,original=False):
  r=subprocess.run([str(x) for x in cmd],capture_output=True,text=True,timeout=240);report['runs'].append(dict(name=name,exit=r.returncode,stdout=r.stdout,stderr=r.stderr,command=[str(x) for x in cmd]));print(name,r.returncode,flush=True)
  if r.returncode:raise RuntimeError(name)
  if original and (r.stdout.count('MMU based DSP memory setup successful')!=1 or r.stderr):raise RuntimeError('Unqualified MMU/diagnostics')
 try:
  with audio_workspace() as scratch:
   resource=scratch/'frequency-shift.bin';resource.write_bytes(payload);seed=scratch/'seed';plan=scratch/'plan'
   main_graph=scratch/'main-graph.bin';main_graph.write_bytes(main_graph_resource(main_graph_rows(memory)))
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,w in memory[name].items():f.write(f'{area:x} {at:x} {w:x}\n')
    for at,w in memory['EXTERNAL'].items():f.write(f'0 {at:x} {w:x}\n')
   buffers={0x5772e:0x72000,0x5772f:0x72200,0x57730:0x73000,0x57731:0x73200,0x57745:0x72400,0x5774c:0x72600,0x57751:0x72800,0x57754:0x72a00,0x5775b:0x74000,0x5775e:0x74200,0x57797:0x72c00,0x5779f:0x72e00,0x577a4:0x75000,0x577a7:0x75200,0x577ae:0x75400,0x577b1:0x75600,0x577e6:0x75800}
   bindings={}
   def resolve(v):
    if v<0x800000:return v
    identity=v&0x7ffff
    if identity in buffers:return buffers[identity]
    if identity not in bindings:bindings[identity]=0x76000+len(bindings)
    return bindings[identity]
   lines=[]
   for n in recipe['nodes']:
    args=n['args']
    if n['kind']=='frequency':args=[args[1],args[0],args[2]]
    lines.append(f'{n["descriptor"]:x} '+' '.join(f'{resolve(v):x}' for v in args))
   plan.write_text('\n'.join(lines)+'\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp'
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   extra=['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else ['-O2'];source=root/'comparison/reference/filterbank_frequency_shift_check.cpp';binary=scratch/'check'
   report['libraries_sha256']={str(q.relative_to(a.original_build)):sha256(q) for q in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
   run('original-build',['c++',*flags,*extra,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',source,libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary])
   report['source_sha256']=sha256(source);report['binary_sha256']=sha256(binary);report['resource_sha256']=sha256(resource)
   report['driver_sha256']=sha256(Path(__file__));report['extractor_sha256']=sha256(root/'research/extract_filterbank_frequency_shift.py')
   report['headers_sha256']={n:sha256(root/'include/virion'/n) for n in ('ti2_filterbank_frequency_shift.hpp','ti2_filterbank_ring.hpp','ti2_main_highpass.hpp','ti2_character_kernels.hpp','ti2_fx_oscillator.hpp','ti2_character_graph.hpp','ti2_word_output_resources.hpp','ti2_word_output_runtime.hpp','ti2_word_output_plan.hpp')}
   run('original-test',[binary,seed,resource,plan],original=True)
   if a.live_context_directory:
    contexts=[];report['live_context_sha256']={}
    for rate in (44100,48000):
     path=a.live_context_directory/f'context-{rate}.json';data=json.loads(path.read_text());report['live_context_sha256'][str(rate)]=sha256(path)
     require(data['firmware_sha256']==origin['firmware_sha256'],'Mismatched live firmware')
     for epoch in data['snapshots']:
      for core in epoch['cores']:
       convert=lambda v:v-0x1000000 if v&0x800000 else v
       contexts.append([convert(core[n]) for n in ('y43','x54146','y4a','y4b')])
    live=scratch/'live-contexts';live.write_text('\n'.join(' '.join(map(str,row)) for row in contexts)+'\n')
    report['actual_context_count']=len(contexts);run('original-live-test',[binary,seed,resource,plan,live],original=True)
   report['native_sources_sha256']={}
   for stem in ('ti2_filterbank_frequency_shift','ti2_filterbank_ring','ti2_character_graph','ti2_character_runtime','ti2_filterbank_vowel','ti2_word_output','ti2_analog_boost_word'):
    native=scratch/stem;cpp=root/'tests'/(stem+'_test.cpp');report['native_sources_sha256'][stem]=sha256(cpp)
    run(stem+'-build',['c++',*flags,*extra,cpp,root/'tests/allocation_probe.cpp','-o',native])
    run(stem+'-test',[native,*([resource] if stem=='ti2_filterbank_frequency_shift' else [main_graph] if stem=='ti2_word_output' else [])])
 finally:
  report['scratch_removed']=not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
