#!/usr/bin/env python3
"""Qualify full-State receiver registry control receivers against original firmware."""
import argparse,json,subprocess,importlib.metadata,importlib.util
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
FIRMWARE_SHA256='8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a'
def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ('firmware','original-source','original-build','output'):p.add_argument('--'+name,type=Path,required=True)
 p.add_argument('--ubsan',action='store_true');p.add_argument('--native-only',action='store_true');a=p.parse_args();root=Path(__file__).resolve().parents[1];spec=importlib.util.spec_from_file_location('virion_reference_diagnostics',root/'comparison/reference_diagnostics.py');diagnostics=importlib.util.module_from_spec(spec);spec.loader.exec_module(diagnostics);require(not a.output.exists(),'Use fresh receipt');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware')
 _,_,memory,origin=extract(a.firmware.read_bytes());report=dict(**origin,scope='Full-State recovered receiver registry: original entry-context directCB4 protocol cohort; native pending-write, activeflush and explicit entry/reached higherSingle stack contracts; paused PeripheralsNop, no live timing/full-renderer claim',runs=[],ubsan=a.ubsan,dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
 frozen=[root/p for p in ('tests/ti2_canonical_receiver_registry_test.cpp','comparison/reference/canonical_receiver_registry_check.cpp','include/virion/ti2_canonical_receiver_services.hpp','include/virion/ti2_canonical_controllers128.hpp','include/virion/ti2_canonical_extended_fx_controls.hpp','include/virion/ti2_canonical_extra_envelope_controls.hpp','include/virion/ti2_canonical_extended_controls.hpp','include/virion/ti2_canonical_user_arp_control.hpp','include/virion/ti2_canonical_ordinary96_controls.hpp','include/virion/ti2_canonical_control_modes.hpp','include/virion/ti2_canonical_note_flush_state.hpp','include/virion/ti2_canonical_controllers64.hpp','include/virion/ti2_canonical_lfo_initialization.hpp','include/virion/ti2_canonical_voice_initialization.hpp','include/virion/ti2_canonical_activation.hpp','include/virion/ti2_shared_noise_owner.hpp','include/virion/ti2_canonical_ordinary32_controls.hpp','include/virion/ti2_canonical_remaining_controls.hpp','include/virion/ti2_canonical_ordinary_controls.hpp','include/virion/ti2_canonical_sustain_control.hpp','include/virion/ti2_canonical_mode_controls.hpp','include/virion/ti2_canonical_effect_controls.hpp','include/virion/ti2_canonical_character_control.hpp','include/virion/ti2_canonical_clock.hpp','include/virion/ti2_canonical_program_lifecycle.hpp','include/virion/ti2_canonical_cb4.hpp','include/virion/ti2_canonical_key_reset.hpp','include/virion/ti2_canonical_retirement.hpp','include/virion/ti2_canonical_note_flush_state.hpp','include/virion/ti2_canonical_part_context.hpp','include/virion/ti2_canonical_program_context.hpp','include/virion/ti2_canonical_allocation.hpp','include/virion/ti2_canonical_resource_release.hpp','include/virion/ti2_canonical_budget_primitives.hpp','include/virion/ti2_canonical_registers.hpp','include/virion/ti2_canonical_bus.hpp','include/virion/ti2_canonical_linked_shrink.hpp')]+[Path(__file__)];before={str(p.relative_to(root)):sha256(p) for p in frozen}
 scratch=None
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed'
   with seed.open('w') as stream:
    for area,name in enumerate(('P','X','Y')):
     for address,value in memory[name].items():stream.write(f'{area:x} {address:x} {value:x}\n')
    for address,value in memory['EXTERNAL'].items():stream.write(f'0 {address:x} {value:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp';libraries=[libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a'];report['libraries_sha256']={str(p.relative_to(a.original_build)):sha256(p) for p in libraries}
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1'];flags+=['-O1','-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else ['-O2']
   report['shared_headers_sha256']={name:sha256(Path(get_include())/'dsp_lab'/name) for name in ('runtime_memory.hpp','runtime_integer.hpp','runtime_addressing.hpp','words.hpp')};binary=scratch/'original'
   for name,cmd in ([] if a.native_only else [('original-build',['c++',*flags,'-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/canonical_receiver_registry_check.cpp',*libraries,'-lpthread','-o',binary]),('original',[binary,seed])]):
    run=subprocess.run(list(map(str,cmd)),capture_output=True,text=True,timeout=600);report['runs'].append(dict(name=name,command=list(map(str,cmd)),exit=run.returncode,stdout=run.stdout,stderr=run.stderr));print(name,run.returncode,run.stdout[-3000:],run.stderr[-3000:],flush=True);require(run.returncode==0 and not run.stderr,name+' failed')
    if name=='original':
     require(run.stdout.count('MMU based DSP memory setup successful')==1 and 'fallback' not in run.stdout.lower(),'Genuine MMU required');log=scratch/'original.log';log.write_text(run.stdout);report['runs'][-1]['diagnostics']=dict(**diagnostics.check_reference_log(log),mmu_mappings=1)
   native=scratch/'native'
   for name,cmd in [('native-build',['c++',*flags,root/'tests/ti2_canonical_receiver_registry_test.cpp',root/'tests/allocation_probe.cpp','-o',native]),('native',[native])]:
    run=subprocess.run(list(map(str,cmd)),capture_output=True,text=True,timeout=600);report['runs'].append(dict(name=name,command=list(map(str,cmd)),exit=run.returncode,stdout=run.stdout,stderr=run.stderr));print(name,run.returncode,run.stdout[-3000:],run.stderr[-3000:],flush=True);require(run.returncode==0 and not run.stderr,name+' failed')
   report['source_stable']=before=={str(p.relative_to(root)):sha256(p) for p in frozen};require(report['source_stable'],'Source changed');report['source_sha256']=before
 finally:
  report['scratch_removed']=scratch is None or not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
