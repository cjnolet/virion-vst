#!/usr/bin/env python3
"""Compare Classic Chorus1 components and ordered heap aliases to TI2 instructions."""
import argparse,importlib.metadata,importlib.util,json,subprocess
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256,write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract,require
from extract_classic_chorus_word import recover
from extract_biquad_denominator import FIRMWARE_SHA256

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('firmware','original-source','original-build','output'):p.add_argument('--'+name,type=Path,required=True)
 p.add_argument('--live-context-directory',type=Path);p.add_argument('--ubsan',action='store_true');a=p.parse_args();root=Path(__file__).resolve().parents[1]
 require(not a.output.exists(),'Use a fresh receipt');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware');_,_,memory,origin=extract(a.firmware.read_bytes())
 spec=importlib.util.spec_from_file_location('virion_reference_diagnostics',root/'comparison/reference_diagnostics.py');diagnostics=importlib.util.module_from_spec(spec);spec.loader.exec_module(diagnostics)
 report=dict(**origin,scope='Classic Chorus1 component audio/control/constructor/heap-alias exactness; not full MAIN, EQ/Phaser, automatic playback or hardware qualification',ubsan=a.ubsan,runs=[],dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
 scratch=None
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed';resource=scratch/'chorus.bin';resource.write_bytes(recover(memory))
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,w in memory[name].items():f.write(f'{area:x} {at:x} {w:x}\n')
    for at,w in memory['EXTERNAL'].items():f.write(f'0 {at:x} {w:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp';binary=scratch/'original';source=root/'comparison/reference/classic_chorus_word_check.cpp'
   flags=['-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',str(cpu),'-isystem',str(cpu/'asmjit/src'),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   if a.ubsan:flags+=['-fsanitize=undefined','-fno-sanitize-recover=all']
   def run(name,command,original=False):
    command=list(map(str,command));result=subprocess.run(command,capture_output=True,text=True,timeout=240);entry=dict(name=name,command=command,exit=result.returncode,stdout=result.stdout,stderr=result.stderr);report['runs'].append(entry);print(name,result.returncode,flush=True)
    require(result.returncode==0 and not result.stderr,name+' failed')
    if original:
     require(result.stdout.count('MMU based DSP memory setup successful')==1,'Missing genuine MMU');log=scratch/(name+'.log');log.write_text(result.stdout);entry['diagnostics']=dict(**diagnostics.check_reference_log(log),mmu_mappings=1)
   run('original-build',['c++',*flags,source,libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary]);run('original-generated',[binary,seed],True)
   if a.live_context_directory:
    rates=[];report['live_context_sha256']={}
    for rate in (44100,48000):
     path=a.live_context_directory/f'context-{rate}.json';context=json.loads(path.read_text());require(context['firmware_sha256']==FIRMWARE_SHA256,'Wrong context firmware');require(context['diagnostics']['emulator_faults']==0 and context['diagnostics']['mmu_mappings']==2,'Invalid original context');report['live_context_sha256'][str(rate)]=sha256(path)
     for snapshot in context['snapshots']:
      for core in snapshot['cores']:rates.append(core['x484b5'])
    actual=scratch/'actual-rates';actual.write_text(''.join(str(w-0x1000000 if w&0x800000 else w)+'\n' for w in rates));report['actual_two_dsp_contexts']=len(rates);run('original-actual-rates',[binary,seed,actual],True)
   stems=('ti2_control_classic_chorus','ti2_word_output','ti2_classic_delay_word','ti2_classic_reverb','ti2_distortion_classic_graph','ti2_distortion_common_graph','ti2_distortion_rate','ti2_filterbank_comb','ti2_character_cabinet','ti2_fx_global_owner')
   for stem in stems:
    native=scratch/stem;run(stem+'-build',['c++',*flags,root/'tests'/(stem+'_test.cpp'),root/'tests/allocation_probe.cpp','-o',native]);run(stem+'-synthetic',[native])
    if stem=='ti2_control_classic_chorus':run(stem+'-original-resource',[native,resource])
   report['source_sha256']={str(path.relative_to(root)):sha256(path) for path in (source,root/'research/check_classic_chorus_word.py',root/'research/extract_classic_chorus_word.py',root/'include/virion/ti2_classic_chorus_word.hpp',root/'include/virion/ti2_classic_delay.hpp',root/'include/virion/ti2_classic_reverb.hpp',root/'include/virion/ti2_word_output_resources.hpp',root/'include/virion/ti2_word_output_plan.hpp',root/'include/virion/ti2_word_output_runtime.hpp',*[root/'tests'/(stem+'_test.cpp') for stem in stems])}
   report['resource_sha256']=sha256(resource);report['original_binary_sha256']=sha256(binary);report['shared_headers_sha256']={name:sha256(Path(get_include())/'dsp_lab'/name) for name in ('runtime_integer.hpp','runtime_addressing.hpp','runtime_memory.hpp','runtime_fixed_interpolation.hpp')};report['original_library_sha256']={str(path.relative_to(a.original_build)):sha256(path) for path in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
 finally:
  report['scratch_removed']=scratch is None or not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
