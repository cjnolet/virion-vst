#!/usr/bin/env python3
"""Qualify the literal cached WavePWM source graph against original instructions."""
import argparse,importlib.metadata,json,subprocess,sys
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_wavepwm_word_source import recover
from extract_wavetable_word_source import recover as wave_recover

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for n in ('firmware','original-source','original-build','waves','output'):p.add_argument('--'+n,type=Path,required=True)
 p.add_argument('--ubsan',action='store_true');p.add_argument('--development-include',type=Path);p.add_argument('--live-context-directory',type=Path);p.add_argument('--skip-native',action='store_true');a=p.parse_args();root=Path(__file__).resolve().parents[1]
 require(not a.output.exists(),'fresh receipt required');require(sha256(a.firmware)==FIRMWARE_SHA256,'firmware mismatch')
 _,_,memory,origin=extract(a.firmware.read_bytes())
 files=['include/virion/ti2_wavepwm_word_source.hpp','include/virion/ti2_wavetable_word_source.hpp','include/virion/ti2_wavetable_pwm.hpp','include/virion/ti2_character_graph.hpp','comparison/reference/wavepwm_word_source_check.cpp','research/check_wavepwm_word_source.py','research/extract_wavepwm_word_source.py','tests/ti2_control_wavepwm_source_test.cpp']
 report=dict(**origin,scope='Literal cached WavePWM source graph, retained histories and canonical scratch; no automatic compiler, quality or complete renderer qualification',pending_published_divider=bool(a.development_include),dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')),sources={n:sha256(root/n) for n in files},waves_sha256=sha256(a.waves),runs=[])
 scratch=None
 def run(name,cmd,original=False):
  r=subprocess.run([str(x)for x in cmd],cwd=root,capture_output=True,text=True,timeout=300)
  report['runs'].append(dict(name=name,command=list(map(str,cmd)),exit=r.returncode,stdout=r.stdout,stderr=r.stderr));print(name,r.returncode,r.stdout[-2000:],r.stderr[-4000:],flush=True)
  if r.returncode:raise RuntimeError(name)
  if original:
   sys.path.insert(0,str(root/'comparison'))
   from reference_diagnostics import check_reference_log
   log=scratch/(name+'.log');log.write_text(r.stdout+r.stderr);report['runs'][-1]['diagnostics']=check_reference_log(log,require_mmu=False)
   if r.stdout.count('MMU based DSP memory setup successful')!=1 or r.stderr:raise RuntimeError('genuine MMU/diagnostic gate')
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed'
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,w in memory[name].items():f.write(f'{area:x} {at:x} {w:x}\n')
    for at,w in memory['EXTERNAL'].items():f.write(f'0 {at:x} {w:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp'
   report['original_libraries_sha256']={str(p):sha256(p) for p in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
   includes=[a.development_include]if a.development_include else [get_include()]
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),*['-I'+str(x)for x in includes],'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   mode=['-O1','-fsanitize=undefined','-fno-sanitize-recover=all']if a.ubsan else ['-O2']
   report['shared_divider_sha256']=sha256(Path(includes[0])/'dsp_lab/runtime_division.hpp')
   binary=scratch/'original'
   run('build',['c++',*flags,*mode,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/wavepwm_word_source_check.cpp',libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary]);report['binary_sha256']=sha256(binary)
   run('original',[binary,seed,a.waves],True)
   live=[]
   if a.live_context_directory:
    for rate in (44100,48000):
     path=a.live_context_directory/f'context-{rate}.json';data=json.loads(path.read_text());report.setdefault('actual_y43_sources',{})[str(rate)]=sha256(path)
     for epoch in data['snapshots']:
      for core in epoch['cores']:
       v=core['y43'];live.append(v-0x1000000 if v&0x800000 else v)
    liveFile=scratch/'live';liveFile.write_text(' '.join(map(str,live))+'\n');report['actual_y43_count']=len(live);run('original-recorded-y43',[binary,seed,a.waves,liveFile],True)
   if not a.skip_native:
    spread=scratch/'spread';spread.write_bytes(recover(memory));wave=scratch/'wave-control';wave.write_bytes(wave_recover(memory)[0]);report['private_resource_sha256']={'spread':sha256(spread),'sampler_controls':sha256(wave)}
    native=scratch/'native';run('native-build',['c++',*flags,*mode,root/'tests/ti2_control_wavepwm_source_test.cpp',root/'tests/allocation_probe.cpp','-o',native]);run('native-synthetic',[native]);run('native-authenticated',[native,a.waves,wave,spread])
 finally:
  report['scratch_removed']=scratch is None or not scratch.exists();report['sources_stable']=report['sources']=={n:sha256(root/n)for n in files};write_json(a.output,report)
 require(report['sources_stable'],'source changed during qualification')
if __name__=='__main__':main()
