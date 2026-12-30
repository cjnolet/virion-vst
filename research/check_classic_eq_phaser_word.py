#!/usr/bin/env python3
"""Exact original EQ/Phaser and canonical owner gates; no full-host parity claim."""
import argparse,importlib.util,importlib.metadata,json,subprocess
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256,write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract,require
from extract_classic_eq_phaser_word import recover
from extract_lfo_word_resources import recover as lfo_resource
from extract_biquad_denominator import FIRMWARE_SHA256

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('firmware','original-source','original-build','output'):p.add_argument('--'+name,type=Path,required=True)
 p.add_argument('--live-context-directory',type=Path);p.add_argument('--ubsan',action='store_true');a=p.parse_args();root=Path(__file__).resolve().parents[1]
 require(not a.output.exists(),'Use a fresh scalar receipt');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware');_,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=recover(memory)
 spec=importlib.util.spec_from_file_location('virion_reference_diagnostics',root/'comparison/reference_diagnostics.py');diagnostics=importlib.util.module_from_spec(spec);spec.loader.exec_module(diagnostics)
 source=root/'comparison/reference/classic_eq_phaser_word_check.cpp';header=root/'include/virion/ti2_classic_eq_phaser_word.hpp';frozen=[source,header,root/'include/virion/ti2_word_output_runtime.hpp',root/'include/virion/ti2_classic_delay.hpp',root/'include/virion/ti2_classic_reverb.hpp']
 initial={str(path.relative_to(root)):sha256(path) for path in frozen};report=dict(**origin,scope='Exact EQ50773, Phaser509D6, literal56388 body before scheduler join, constructors, controls, allocations and native composition. Recorded two-DSP rate/noise words are combined with explicitly controlled test states/clock geometry; not a full live-preset or hardware capture.',ubsan=a.ubsan,runs=[],recipe=recipe,source_sha256=initial,dsp_lab_version=importlib.metadata.version('freqheads-dsp-lab'))
 scratch=None
 try:
  with audio_workspace() as scratch:
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp';binary=scratch/'original';seed=scratch/'memory.words';resource=scratch/'controls.bin';waves=scratch/'lfo.txt';resource.write_bytes(payload);waves.write_text(lfo_resource(memory))
   flags=['-std=c++17',*(['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else ['-O2']),'-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1','-isystem',str(cpu),'-isystem',str(cpu/'asmjit/src')]
   with seed.open('w') as out:
    for area,name in enumerate(('P','X','Y')):
     for address,value in memory[name].items():out.write(f'{area:x} {address:x} {value:x}\n')
    for address,value in memory['EXTERNAL'].items():out.write(f'0 {address:x} {value:x}\n')
   def run(name,command,original=False):
    result=subprocess.run(list(map(str,command)),capture_output=True,text=True);entry=dict(name=name,command=list(map(str,command)),exit=result.returncode,stdout=result.stdout,stderr=result.stderr);report['runs'].append(entry);write_json(a.output,report);print(name,result.returncode,flush=True)
    require(result.returncode==0 and not result.stderr,name+' failed')
    if original:
     require(result.stdout.count('MMU based DSP memory setup successful')==1,'Missing genuine MMU');log=scratch/(name+'.log');log.write_text(result.stdout);entry['diagnostics']=dict(**diagnostics.check_reference_log(log),mmu_mappings=1)
   run('original-build',['c++',*flags,source,libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary])
   for mode in ('eq','phaser','producers','allocation','chain'):run('original-generated-'+mode,[binary,seed,mode],True)
   if a.live_context_directory:
    rows=[];report['recorded_context_sha256']={}
    for rate in (44100,48000):
     path=a.live_context_directory/f'context-{rate}.json';data=json.loads(path.read_text());require(data['firmware_sha256']==FIRMWARE_SHA256 and data['diagnostics']['emulator_faults']==0 and data['diagnostics']['mmu_mappings']==2,'Invalid recorded original contexts');report['recorded_context_sha256'][str(rate)]=sha256(path)
     for snap in data['snapshots']:
      for core in snap['cores']:rows.append([int(w)-0x1000000 if int(w)&0x800000 else int(w) for w in (core['x484b5'],core['x484b7'],core['x4c000'])])
    rates=scratch/'rates.txt';rates.write_text(''.join(' '.join(map(str,row))+'\n' for row in rows));report['recorded_two_dsp_contexts']=len(rows)
    for mode in ('eq','phaser','producers','allocation','chain'):run('original-recorded-rates-'+mode,[binary,seed,mode,rates],True)
   stems=('ti2_control_classic_eq_phaser','ti2_word_output','ti2_classic_delay_word','ti2_classic_reverb','ti2_control_raw511_late_delay','ti2_control_distortion_spice','ti2_distortion_classic_graph','ti2_distortion_common_graph','ti2_distortion_rate','ti2_character_cabinet','ti2_character_widener','ti2_character_vintage3','ti2_analog_boost_word','ti2_filterbank_comb')
   for stem in stems:
    target=scratch/stem;run(stem+'-build',['c++',*flags,root/'tests'/(stem+'_test.cpp'),root/'tests/allocation_probe.cpp','-o',target]);run(stem+'-synthetic',[target])
    if stem=='ti2_control_classic_eq_phaser':run(stem+'-private-resources',[target,resource,waves])
   report['resource_sha256']={'controls':sha256(resource),'lfo':sha256(waves)};report['original_binary_sha256']=sha256(binary);report['source_stable']=initial=={str(path.relative_to(root)):sha256(path) for path in frozen};require(report['source_stable'],'Source changed during qualification')
   report['source_sha256'].update({str(root/'tests'/(stem+'_test.cpp')):sha256(root/'tests'/(stem+'_test.cpp')) for stem in stems});report['shared_headers_sha256']={name:sha256(Path(get_include())/'dsp_lab'/name) for name in ('runtime_integer.hpp','runtime_addressing.hpp','runtime_memory.hpp','runtime_fixed_interpolation.hpp','runtime_fixed_filters.hpp')};report['status']='pass'
 finally:
  report['scratch_removed']=scratch is None or not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
