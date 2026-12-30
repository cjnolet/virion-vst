#!/usr/bin/env python3
"""Qualify literal cached Formant6/7 sources against original instruction execution."""
import argparse,importlib.metadata,json,os,subprocess,sys
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from dsp_lab.firmware import sign_extend
from extract_effect_presets import extract,require
from extract_formant_word_source import recover
from extract_grain_word_source import recover as grain_recover
from extract_wavetable_word_source import recover as wavetable_recover

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for key in ('firmware','original-source','original-build','waves','output'):p.add_argument('--'+key,type=Path,required=True)
 p.add_argument('--development-include',type=Path);p.add_argument('--live-context-directory',type=Path);a=p.parse_args();root=Path(__file__).resolve().parents[1]
 require(not a.output.exists(),'Use a fresh receipt');_,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=recover(memory);wavePayload,_=wavetable_recover(memory)
 paths=['include/virion/ti2_formant_word_source.hpp','include/virion/ti2_grain_word_source.hpp','include/virion/ti2_grain.hpp','include/virion/ti2_wavetable_pwm.hpp','include/virion/ti2_wavetable_word_source.hpp','include/virion/ti2_advanced_control_descriptors.hpp','comparison/reference/formant_word_source_check.cpp','tests/ti2_control_formant_source_test.cpp','research/extract_formant_word_source.py','research/check_formant_word_source.py']
 hashes={path:sha256(root/path) for path in paths};includes=[Path(get_include())]
 if a.development_include:includes.insert(0,a.development_include.resolve())
 report=dict(**origin,scope='Explicit cached Formant models6/7, constructor fields and retained canonical state; not automatic graph/cache/compiler/voice/host parity',pending_published_divider_qualification=bool(a.development_include),source_sha256=hashes,recipe=recipe,private_wave_sha256=sha256(a.waves),dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')),includes=list(map(str,includes)),runs=[])
 scratch=None
 try:
  with audio_workspace() as scratch:
   report['scratch']=str(scratch);seed=scratch/'seed'
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,v in memory[name].items():f.write(f'{area:x} {at:x} {v:x}\n')
    for at,v in memory['EXTERNAL'].items():f.write(f'0 {at:x} {v:x}\n')
   controls=scratch/'formant.bin';controls.write_bytes(payload);grainControls=scratch/'grain.bin';grainControls.write_bytes(grain_recover(memory)[0]);waveControls=scratch/'wave.bin';waveControls.write_bytes(wavePayload)
   report['private_control_sha256']=sha256(controls);report['seed_sha256']=sha256(seed);report['division_header_sha256']=sha256(includes[0]/'dsp_lab/runtime_division.hpp')
   rates=None
   if a.live_context_directory:
    values=[];report['actual_rate_contexts']={}
    for rate in (44100,48000):
     path=a.live_context_directory/f'context-{rate}.json';d=json.loads(path.read_text());require(d['firmware_sha256']==origin['firmware_sha256'] and d['diagnostics']['emulator_faults']==0 and d['diagnostics']['mmu_mappings']==2,'Invalid actual reference context');report['actual_rate_contexts'][str(rate)]=sha256(path)
     for snapshot in d['snapshots']:
      for core in snapshot['cores']:values.append(sign_extend(core['y43'],24))
    rates=scratch/'rates';rates.write_text(''.join(str(v)+'\n' for v in values));report['actual_rate_context_scope']='Recorded Y43 only; generated independent remaining state and actual explicit constructor arguments'
   cpu=a.original_source/'source/cpu/dsp56300/source';b=a.original_build/'dsp';libraries=[b/path for path in ('dsp56kEmu/libdsp56kEmu.a','dsp56kBase/libdsp56kBase.a','asmjit/libasmjit.a')];report['original_libraries_sha256']={str(path):sha256(path) for path in libraries}
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),*['-I'+str(path) for path in includes],'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   env=dict(os.environ,TMPDIR=str(scratch));env.pop('PYTHONPATH',None)
   def run(name,cmd,original=False):
    r=subprocess.run(list(map(str,cmd)),cwd=root,capture_output=True,text=True,timeout=300,env=env);item=dict(name=name,command=list(map(str,cmd)),exit=r.returncode,stdout=r.stdout,stderr=r.stderr);report['runs'].append(item);write_json(a.output,report);print(name,r.returncode,r.stdout[-1800:],r.stderr[-2000:],flush=True);require(r.returncode==0 and not r.stderr,name+' failed')
    if original:
     sys.path.insert(0,str(root/'comparison'));from reference_diagnostics import check_reference_log
     log=scratch/'original.log';log.write_text(r.stdout);item['diagnostics']=check_reference_log(log,require_mmu=False);require(r.stdout.count('MMU based DSP memory setup successful')==1 and 'fallback' not in r.stdout.lower(),'Genuine MMU required');item['diagnostics']['mmu_mappings']=1
   for mode,opts in [('o2',['-O2']),('ubsan',['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'])]:
    native=scratch/('native-'+mode);original=scratch/('original-'+mode)
    run(mode+'-native-build',['c++',*flags,*opts,root/'tests/ti2_control_formant_source_test.cpp',root/'tests/allocation_probe.cpp','-o',native]);run(mode+'-native-synthetic',[native]);run(mode+'-native-private-resources',[native,a.waves,waveControls,grainControls,controls])
    run(mode+'-original-build',['c++',*flags,*opts,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/formant_word_source_check.cpp',*libraries,'-lpthread','-o',original]);report.setdefault('original_binary_sha256',{})[mode]=sha256(original);run(mode+'-original-generated',[original,seed,a.waves],True)
    if rates:run(mode+'-original-actual-y43',[original,seed,a.waves,rates],True)
   report['source_stable']=hashes=={path:sha256(root/path) for path in paths};require(report['source_stable'],'Source mutation during qualification')
 finally:
  report['scratch_removed']=scratch is None or not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
