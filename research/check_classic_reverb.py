#!/usr/bin/env python3
"""Differential Classic Reverb qualification against the original interpreter."""
import argparse,subprocess,json,importlib.metadata,importlib.util
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_classic_reverb import recover
from extract_biquad_denominator import FIRMWARE_SHA256
def main():
 p=argparse.ArgumentParser(description=__doc__)
 for n in ('firmware','original-source','original-build','output'):p.add_argument('--'+n,type=Path,required=True)
 p.add_argument('--live-context-directory',type=Path);p.add_argument('--dsp-include',type=Path);p.add_argument('--ubsan',action='store_true');a=p.parse_args();root=Path(__file__).resolve().parents[1];require(not a.output.exists(),'Use a fresh receipt');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware');_,_,m,origin=extract(a.firmware.read_bytes());report=dict(**origin,scope='Original Classic Reverb instruction components and explicit word-output composition; not automatic Single playback',ubsan=a.ubsan,cpp_include=str(a.dsp_include or get_include()),runs=[],dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
 spec=importlib.util.spec_from_file_location('virion_reference_diagnostics',root/'comparison/reference_diagnostics.py');diagnostics=importlib.util.module_from_spec(spec);spec.loader.exec_module(diagnostics)
 scratch=None
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed';resource=scratch/'reverb.bin';resource.write_bytes(recover(m))
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,w in m[name].items():f.write(f'{area:x} {at:x} {w:x}\n')
    for at,w in m['EXTERNAL'].items():f.write(f'0 {at:x} {w:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp';binary=scratch/'check';source=root/'comparison/reference/classic_reverb_check.cpp'
   flags=['-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(a.dsp_include or get_include()),'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',str(cpu),'-isystem',str(cpu/'asmjit/src'),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   if a.ubsan:flags+=['-fsanitize=undefined','-fno-sanitize-recover=all']
   commands=[['c++',*flags,str(source),str(libs/'dsp56kEmu/libdsp56kEmu.a'),str(libs/'dsp56kBase/libdsp56kBase.a'),str(libs/'asmjit/libasmjit.a'),'-lpthread','-o',str(binary)],[str(binary),str(seed),str(resource)]]
   for i,cmd in enumerate(commands):
    result=subprocess.run(cmd,text=True,capture_output=True,timeout=240);report['runs'].append(dict(command=cmd,exit=result.returncode,stdout=result.stdout,stderr=result.stderr));print(i,result.returncode,flush=True)
    if result.returncode:raise RuntimeError('build/check failed')
    if i and (result.stdout.count('MMU based DSP memory setup successful')!=1 or result.stderr):raise RuntimeError('Invalid original diagnostics')
    if i:
     log=scratch/'original.log';log.write_text(result.stdout+result.stderr);report['runs'][-1]['diagnostics']=dict(**diagnostics.check_reference_log(log),mmu_mappings=1)
   if a.live_context_directory:
    rates=[];report['live_context_sha256']={}
    for rate in (44100,48000):
     path=a.live_context_directory/f'context-{rate}.json';data=json.loads(path.read_text());require(data['firmware_sha256']==origin['firmware_sha256'],'Mismatched live firmware');require(data['diagnostics']['emulator_faults']==0 and data['diagnostics']['mmu_mappings']==2,'Invalid live context diagnostics');report['live_context_sha256'][str(rate)]=sha256(path)
     for snapshot in data['snapshots']:
      for core in snapshot['cores']:rates.append((core['x484b5'],core['x484b7'],core['y45']))
    live=scratch/'actual-rates';live.write_text(''.join(' '.join(str(v-0x1000000 if v&0x800000 else v) for v in row)+'\n' for row in rates));report['actual_two_dsp_rate_contexts']=len(rates)
    cmd=[str(binary),str(seed),str(resource),str(live)];result=subprocess.run(cmd,text=True,capture_output=True,timeout=240);report['runs'].append(dict(command=cmd,exit=result.returncode,stdout=result.stdout,stderr=result.stderr));print('actual-rates',result.returncode,flush=True)
    if result.returncode or result.stdout.count('MMU based DSP memory setup successful')!=1 or result.stderr:raise RuntimeError('actual rate original check')
    log=scratch/'actual-original.log';log.write_text(result.stdout+result.stderr);report['runs'][-1]['diagnostics']=dict(**diagnostics.check_reference_log(log),mmu_mappings=1)
   native=scratch/'native';cmd=['c++',*flags,str(root/'tests/ti2_classic_reverb_test.cpp'),str(root/'tests/allocation_probe.cpp'),'-o',str(native)];result=subprocess.run(cmd,text=True,capture_output=True);report['runs'].append(dict(command=cmd,exit=result.returncode,stdout=result.stdout,stderr=result.stderr));print('native-build',result.returncode,flush=True)
   if result.returncode:raise RuntimeError('native build')
   result=subprocess.run([str(native),str(resource)],text=True,capture_output=True);report['runs'].append(dict(command=[str(native),str(resource)],exit=result.returncode,stdout=result.stdout,stderr=result.stderr));print('native-test',result.returncode,flush=True)
   if result.returncode or result.stderr:raise RuntimeError('native test')
   result=subprocess.run([str(native)],text=True,capture_output=True);report['runs'].append(dict(command=[str(native)],exit=result.returncode,stdout=result.stdout,stderr=result.stderr));print('native-synthetic-test',result.returncode,flush=True)
   if result.returncode or result.stderr:raise RuntimeError('native synthetic test')
   for stem in ('ti2_word_output','ti2_character_vintage3','ti2_analog_boost_word','ti2_character_widener','ti2_character_cabinet','ti2_filterbank_comb','ti2_character_graph','ti2_lfo_control_owner','ti2_lfo_word_source','ti2_lfo_remaining_wave'):
    check=scratch/stem;cpp=root/'tests'/(stem+'_test.cpp');report.setdefault('native_source_sha256',{})[stem]=sha256(cpp);cmd=['c++',*flags,str(cpp),str(root/'tests/allocation_probe.cpp'),'-o',str(check)];result=subprocess.run(cmd,text=True,capture_output=True,timeout=240);report['runs'].append(dict(command=cmd,exit=result.returncode,stdout=result.stdout,stderr=result.stderr));print(stem+'-build',result.returncode,flush=True)
    if result.returncode:raise RuntimeError(stem+' build')
    result=subprocess.run([str(check)],text=True,capture_output=True,timeout=240);report['runs'].append(dict(command=[str(check)],exit=result.returncode,stdout=result.stdout,stderr=result.stderr));print(stem+'-test',result.returncode,flush=True)
    if result.returncode or result.stderr:raise RuntimeError(stem+' test')
   report['source_hashes']={str(p.relative_to(root)):sha256(p) for p in (root/'research/check_classic_reverb.py',root/'research/extract_classic_reverb.py',root/'include/virion/ti2_classic_reverb.hpp',root/'include/virion/ti2_classic_delay.hpp',root/'include/virion/ti2_word_output_runtime.hpp',root/'include/virion/ti2_word_output_resources.hpp',root/'tests/ti2_classic_reverb_test.cpp')}
   report['shared_headers_sha256']={name:sha256(Path(a.dsp_include or get_include())/'dsp_lab'/name) for name in ('runtime_addressing.hpp','runtime_memory.hpp','runtime_integer.hpp','runtime_fixed_interpolation.hpp')}
   report['libraries_sha256']={str(p.relative_to(a.original_build)):sha256(p) for p in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
   report.update(source_sha256=sha256(source),header_sha256=sha256(root/'include/virion/ti2_classic_reverb.hpp'),resource_sha256=sha256(resource),binary_sha256=sha256(binary))
 finally:
  report['scratch_removed']=scratch is None or not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
