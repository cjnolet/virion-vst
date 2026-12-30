#!/usr/bin/env python3
"""Exact original Classic Delay0 component qualification; private firmware required."""
import argparse,subprocess,json,importlib.metadata
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_lfo_word_resources import recover as lfo_resource
from extract_classic_delay import recover

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for n in ('firmware','original-source','original-build','output'):p.add_argument('--'+n,type=Path,required=True)
 p.add_argument('--dsp-include',type=Path);p.add_argument('--ubsan',action='store_true');a=p.parse_args();require(not a.output.exists(),'Use a fresh receipt');root=Path(__file__).resolve().parents[1]
 require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware');_,_,memory,origin=extract(a.firmware.read_bytes())
 report=dict(**origin,scope='Classic Delay0 positive allocated64-word branch, actual part/control/LFO/single-wrap memory semantics; not Tape1..3 or distinct Reverb subregion, normal MIDI or hardware parity',runs=[],dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
 def run(name,cmd,original=False):
  r=subprocess.run([str(x) for x in cmd],capture_output=True,text=True,timeout=240);report['runs'].append(dict(name=name,exit=r.returncode,stdout=r.stdout,stderr=r.stderr,command=[str(x) for x in cmd]));print(name,r.returncode,r.stdout,r.stderr,flush=True)
  if r.returncode:raise RuntimeError(name)
  if original and (r.stdout.count('MMU based DSP memory setup successful')!=1 or r.stderr or any(marker in r.stdout.lower() for marker in ('dsp 56300 error','illegal instruction','emulatorfault','memory access failed','mmu mapping failed'))):raise RuntimeError('Unqualified MMU/diagnostics')
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed';lfo=scratch/'lfo.txt';lfo.write_text(lfo_resource(memory));controls=scratch/'controls.bin';payload,recipe=recover(memory);controls.write_bytes(payload);report['recipe']=recipe;report['resources_sha256']={'controls':sha256(controls),'lfo':sha256(lfo)}
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,w in memory[name].items():f.write(f'{area:x} {at:x} {w:x}\n')
    for at,w in memory['EXTERNAL'].items():f.write(f'0 {at:x} {w:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp'
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(a.dsp_include or get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   extra=['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else ['-O2'];source=root/'comparison/reference/classic_delay_check.cpp';binary=scratch/'check'
   run('original-build',['c++',*flags,*extra,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',source,libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary])
   report['source_sha256']=sha256(source);report['binary_sha256']=sha256(binary)
   maintained=[root/'include/virion'/n for n in ('ti2_classic_delay.hpp','ti2_lfo_word_source.hpp','ti2_word_output_runtime.hpp','ti2_word_output_resources.hpp')]+[source,root/'research/check_classic_delay.py',root/'research/extract_classic_delay.py',root/'tests/ti2_classic_delay_test.cpp']
   report['maintained_sha256']={str(q.relative_to(root)):sha256(q) for q in maintained}
   include=a.dsp_include or get_include();report['cpp_include']=str(include);report['shared_headers_sha256']={n:sha256(include/'dsp_lab'/n) for n in ('runtime_addressing.hpp','runtime_memory.hpp','runtime_integer.hpp','runtime_fixed_interpolation.hpp')}
   report['libraries_sha256']={str(q.relative_to(a.original_build)):sha256(q) for q in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
   run('original-test',[binary,seed,lfo,controls],original=True)
   for stem in ('ti2_classic_delay_word','ti2_word_output','ti2_lfo_remaining_wave','ti2_lfo_word_source'):
    native=scratch/stem;run(stem+'-build',['c++',*flags,*extra,root/'tests'/(stem+'_test.cpp'),root/'tests/allocation_probe.cpp','-o',native]);run(stem+'-test',[native,*([controls] if stem=='ti2_classic_delay_word' else [])])
   require(report['maintained_sha256']=={str(q.relative_to(root)):sha256(q) for q in maintained},'Maintained source changed during qualification')
 finally:
  report['scratch_removed']=not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
