#!/usr/bin/env python3
"""Qualify original TI2 56BD5 distortion reducers/filters and native admission."""
import argparse,subprocess,json,importlib.metadata,sys
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_distortion_rate_word import recover
from extract_distortion_classic_word import recover as classic_resource,control_resource
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_main_graph_plan import recover as graph_rows,resource as graph_resource

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('firmware','original-source','original-build','output'):p.add_argument('--'+name,type=Path,required=True)
 p.add_argument('--ubsan',action='store_true');a=p.parse_args();require(not a.output.exists(),'Use fresh receipt');root=Path(__file__).resolve().parents[1]
 sys.path.insert(0,str(root/'comparison'));from reference_diagnostics import check_reference_log
 require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware');_,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=recover(memory)
 report=dict(**origin,recipe=recipe,runs=[],scope='56BD5 selectors8–11/18–19 explicit word components; full preset/device acceptance excluded',dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
 def run(name,cmd,original=False):
  result=subprocess.run([str(x) for x in cmd],capture_output=True,text=True,timeout=240);entry=dict(name=name,command=[str(x) for x in cmd],exit=result.returncode,stdout=result.stdout,stderr=result.stderr);report['runs'].append(entry);print(name,result.returncode,flush=True)
  require(result.returncode==0,name+': '+result.stdout+result.stderr)
  if original:
   log=scratch/'diagnostics.log';log.write_text(result.stdout+result.stderr);entry['diagnostics']=check_reference_log(log);require(result.stdout.count('MMU based DSP memory setup successful')==1 and not result.stderr and entry['diagnostics']['emulator_faults']==0,'Unqualified original run');entry['diagnostics']['mmu_mappings']=1
 try:
  with audio_workspace() as scratch:
   resource=scratch/'rate.bin';resource.write_bytes(payload);controls=scratch/'controls.bin';controls.write_bytes(control_resource(memory));classic=scratch/'classic.bin';classic.write_bytes(classic_resource(memory)[0]);graph=scratch/'graph.bin';graph.write_bytes(graph_resource(graph_rows(memory)));seed=scratch/'seed'
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,word in memory[name].items():f.write(f'{area:x} {at:x} {word:x}\n')
    for at,word in memory['EXTERNAL'].items():f.write(f'0 {at:x} {word:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp'
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1','-O2']
   if a.ubsan:flags+=['-fsanitize=undefined','-fno-sanitize-recover=all']
   source=root/'comparison/reference/distortion_rate_word_check.cpp';binary=scratch/'check';report['source_sha256']=sha256(source);report['libraries_sha256']={str(x):sha256(x) for x in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
   run('original-build',['c++',*flags,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',source,libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary]);report['binary_sha256']=sha256(binary);report['resource_sha256']=sha256(resource);report['controls_sha256']=sha256(controls)
   run('original-test',[binary,seed,resource,controls],True)
   source=root/'tests/ti2_distortion_rate_test.cpp';report['native_source_sha256']=sha256(source);native=scratch/'native';run('native-build',['c++',*flags,source,root/'tests/allocation_probe.cpp','-o',native]);run('native-synthetic',[native]);run('native-original-resources',[native,resource,controls,classic,graph])
   for stem in ('ti2_distortion_common_graph','ti2_distortion_classic_word','ti2_distortion_classic_graph','ti2_word_output','ti2_analog_boost_word','ti2_character_cabinet','ti2_character_widener'):
    source=root/'tests'/(stem+'_test.cpp');native=scratch/stem;report.setdefault('regression_source_sha256',{})[stem]=sha256(source);run(stem+'-build',['c++',*flags,source,root/'tests/allocation_probe.cpp','-o',native]);run(stem+'-test',[native,*([graph] if stem=='ti2_word_output' else [])])
   report['headers_sha256']={str(x.relative_to(root)):sha256(x) for x in sorted((root/'include/virion').glob('ti2_distortion_*.hpp'))};report['driver_sha256']=sha256(Path(__file__));report['extractor_sha256']=sha256(root/'research/extract_distortion_rate_word.py')
 finally:
  report['scratch_removed']=not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
