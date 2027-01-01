#!/usr/bin/env python3
"""Qualify actual canonical TI2 loader/startup stages."""
import argparse,subprocess,importlib.util,importlib.metadata,json,shutil
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import require
from extract_canonical_startup import recover
from extract_biquad_denominator import FIRMWARE_SHA256

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for key in ('firmware','original-source','original-build','output'):p.add_argument('--'+key,type=Path,required=True)
 p.add_argument('--ubsan',action='store_true')
 mode=p.add_mutually_exclusive_group()
 mode.add_argument('--calibration',action='store_true',help='Check the staged cold panel calibration and admitted SHI transfers')
 mode.add_argument('--pre-output',action='store_true',help='Check the P5385F input, builder and resource handoffs to P53865')
 mode.add_argument('--cold-owner',action='store_true',help='Carry completed calibration into native part registers and the first MAIN frame, then reclaim and allocate both cold scratch pools')
 mode.add_argument('--cold-control-clear',action='store_true',help='Verify the P51B0B counted RAM clear with live original board events')
 mode.add_argument('--cold-matrix-setup',action='store_true',help='Verify the P51DC1 matrix defaults with live original board events')
 mode.add_argument('--cold-control-defaults',action='store_true',help='Verify the live P4F6F5 and P536FB default stores')
 mode.add_argument('--cold-part-defaults',action='store_true',help='Verify the P51983 Single-part defaults and P50C89 fixed-point setup')
 mode.add_argument('--cold-catalog-entry',action='store_true',help='Verify late defaults and both P4F10E retained catalog outcomes')
 mode.add_argument('--cold-prototype',action='store_true',help='Verify the first live P52F46 prototype replication through P52F36')
 mode.add_argument('--cold-host-setup',action='store_true',help='Check live P523C3 HDI setup and original queued receive IRQ admission')
 mode.add_argument('--cold-serial',action='store_true',help='Verify the cold P52000 serial wait with live ESAI interrupts and P4F0F9 handoff')
 mode.add_argument('--cold-role',action='store_true',help='Verify P51FA3 cold startup through the TI2 role-specific X and common Y serial setup')
 p.add_argument('--cold-main-jit',action='store_true',help='Measure original first-MAIN model cycles during the --cold-owner comparison')
 p.add_argument('--startup-reference-receipt',type=Path,help='Earlier qualified P53871 mixed JIT/interpreter startup receipt')
 a=p.parse_args();require(not a.output.exists(),'Use fresh receipt');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware');root=Path(__file__).resolve().parents[1];stores,resource,origin=recover(a.firmware.read_bytes())
 require(not a.cold_main_jit or a.cold_owner,'--cold-main-jit requires --cold-owner')
 serial_replay=a.cold_serial or a.cold_host_setup or a.cold_control_clear or a.cold_matrix_setup or a.cold_control_defaults or a.cold_part_defaults or a.cold_catalog_entry or a.cold_prototype
 source=root/'comparison/reference'/('canonical_cold_serial_call_check.cpp' if serial_replay else 'canonical_cold_role_check.cpp' if a.cold_role else 'canonical_pre_output_frame_check.cpp' if a.pre_output else 'canonical_cold_calibration_check.cpp' if a.calibration or a.cold_owner else 'boot_ram_check.cpp')
 files=[source,Path(__file__),root/'research/extract_canonical_startup.py',root/'requirements-dsp-lab.txt',*sorted((root/'include/virion').glob('*.hpp'))]
 initial={str(x.relative_to(root)):sha256(x)for x in files};origin.pop('scope',None)
 staged=a.calibration or a.pre_output or a.cold_owner or serial_replay
 scope=('P4F120 calibration through P53871/P56287 with native part return registers, both live scratch releases, first MAIN entry P53840 with DMA retained, declared idle CPU steps through both DMA IRQs, P53C24 reclamation and P53B0F reallocation. Eight ordinary and eight changed-address/register carry cases; no autonomous cold-board clock claim.' if a.cold_owner else 'P5385F/P5213E → P550AA → P53C24 → P53865; bounded builder and DMA-only resource cases' if a.pre_output else 'P4F120/P52E1D staged cold calibration with independent RAM, declared SHI peer inputs, original Timer 0 P56 and P293 trampoline through RTI; excludes autonomous device timing' if a.calibration else 'Master/slave cold RAM instruction segments,post-default RAM andP922; excludesperipheralhandshake/ADCfeedback')
 if a.cold_role:scope='Original P51FA3 port writes and HDI role-latch read, then actual role branch and X ESAI startup through each X role and its GPIO/DAX and RAM/vector continuation into common Y ESAI setup. Stops at P51FF6 before the first unmasked IRQ/prelude or P52000 call.'
 if a.cold_serial:scope='Original P51FF6 through P52000 live X/Y serial clock and concrete admitted IRQs, to first P4F0F9 callee entry using matched cold registers and controlled clock.'
 if a.cold_host_setup:scope='P51FF6 serial handoff and first P4F0F9 JSR through P523C3/P19B to P4F0FB, with live HDI wakes and original short/long ring IRQs under explicit queued and empty controls.'
 if a.cold_prototype:scope='P51FF6 through the first live P52F34/P52F46 prototype replication. Compare nested loops, live board/IRQ epochs and complete banks at P52F36 on both processor roles, with fresh RAM and nonzero destination canaries.'
 if a.cold_catalog_entry:scope='P51FF6 through P4F10E and the real P52F34 call or P4F110 fallthrough, from both processor roles with zero and retained catalog pointers.'
 if a.cold_part_defaults:scope='P51FF6 through P4F107 with live Single-part defaults, inactive external-part loop and P50C89 fixed-point setup.'
 if a.cold_control_defaults:scope='P51FF6 through P4F103 with live control-clear, Single matrix setup and both control-default calls.'
 if a.cold_matrix_setup:scope='Cold serial and HDI setup followed by the live P51B0B control clear and P51DC1 Single matrix initialization, through P4F0FF.'
 if a.cold_control_clear:scope='P51FF6 through P523C3, then the P51B0B counted Y clear with actual retained loop frame and live board/IRQ epochs through P4F0FD.'
 report=dict(**origin,scope=scope,ubsan=a.ubsan,cold_main_jit=a.cold_main_jit,runs=[],source_sha256=initial,dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')));scratch=None
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed'
   with seed.open('w')as f:
    for area,at,value in stores:f.write(f'{(1,2,0)[area]:x} {at:x} {value:x}\n')
   resource_path=scratch/'loader.vbcs';resource_path.write_bytes(resource)
   frozen=root
   if a.cold_owner or a.cold_role or serial_replay:
    frozen=scratch/'source'
    shutil.copytree(root/'include',frozen/'include')
    frozen_source=frozen/source.relative_to(root)
    frozen_source.parent.mkdir(parents=True)
    shutil.copyfile(source,frozen_source)
    frozen_files=[frozen_source,*sorted((frozen/'include/virion').glob('*.hpp'))]
    initial={str(x.relative_to(frozen)):sha256(x)for x in frozen_files}
    report['source_sha256']=initial
    report['recipe_sha256']=sha256(Path(__file__))
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp';binary=scratch/'original';flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(frozen/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']+(['-O1','-fsanitize=undefined','-fno-sanitize-recover=all']if a.ubsan else['-O2'])
   libraries=(libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')
   if a.cold_role:
    cache=a.original_build/'CMakeCache.txt';config=cache.read_text().splitlines()
    require('DSP56K_FORCE_INTERPRETER:BOOL=OFF' in config and 'DSP56300_DEBUGGER:BOOL=OFF' in config,'Qualified JIT archive configuration required')
    require(report['dsp_lab'].get('vcs_info',{}).get('commit_id')=='a5805e7b7645f9d62a6ecd4030991bab52bf9edf','Pinned DSP Lab installation required')
    report['reference_cache_sha256']=sha256(cache)
   if staged and not a.cold_owner:
    flags+=['-DDSP56K_FORCE_INTERPRETER']
    provenance=a.original_build/'provenance.json';backend=json.loads(provenance.read_text())
    require(backend['source_stable'] and backend['mode_probe']['stdout']=='PASS g_useJIT=false FORCE_INTERPRETER\n','Qualified interpreter archives required')
    require(all(sha256(cpu/name)==value for name,value in backend['source_sha256'].items()),'Reference source changed after build')
    require(all(sha256(path)==backend['libraries_sha256'][str(path.relative_to(a.original_build))] for path in libraries),'Reference archive changed after build')
    require(report['dsp_lab'].get('vcs_info',{}).get('commit_id')=='a5805e7b7645f9d62a6ecd4030991bab52bf9edf','Pinned DSP Lab installation required')
    report['reference_build_provenance_sha256']=sha256(provenance)
   if a.cold_owner:
    require(a.startup_reference_receipt,'Give the qualified prior P53871 startup receipt')
    prior=json.loads(a.startup_reference_receipt.read_text())
    require(prior['firmware_sha256']==FIRMWARE_SHA256 and prior['source_stable'] and
            any(run['name']=='original' and run['exit']==0 and 'resource_native=1' in run['stdout'] and
                run['diagnostics']['emulator_faults']==0 for run in prior['runs']),
            'Prior startup receipt must contain a clean P53871 MMU result')
    require(all(sha256(path)==prior['original_library_sha256'][str(path.relative_to(a.original_build))] for path in libraries),
            'Use the exact archives from the qualified P53871 run')
    require(report['dsp_lab'].get('vcs_info',{}).get('commit_id')=='a5805e7b7645f9d62a6ecd4030991bab52bf9edf','Pinned DSP Lab installation required')
    report['startup_reference_receipt_sha256']=sha256(a.startup_reference_receipt)
   def run(name,cmd,original=False):
    r=subprocess.run(list(map(str,cmd)),capture_output=True,text=True,timeout=300);report['runs'].append(dict(name=name,command=list(map(str,cmd)),exit=r.returncode,stdout=r.stdout,stderr=r.stderr));print(name,r.returncode,r.stdout,r.stderr,flush=True);require(r.returncode==0 and not r.stderr,name+' failed')
    if original:
     spec=importlib.util.spec_from_file_location('diagnostics',root/'comparison/reference_diagnostics.py');d=importlib.util.module_from_spec(spec);spec.loader.exec_module(d);log=scratch/'original.log';log.write_text(r.stdout);require(r.stdout.count('MMU based DSP memory setup successful')==(32 if a.cold_role else 16 if a.cold_owner else 4 if a.cold_host_setup or a.cold_catalog_entry or a.cold_prototype else 2 if serial_replay else 1 if staged else 2) and 'fallback' not in r.stdout.lower(),'Genuine MMU required');report['runs'][-1]['diagnostics']=d.check_reference_log(log)
   run('original-build',['c++',*flags,'-DNDEBUG','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',frozen/source.relative_to(root),*libraries,'-lpthread','-o',binary])
   run('original',[binary,seed,'--cold-main-jit' if a.cold_main_jit else '--cold-owner'] if a.cold_owner else [binary,seed,'--cold-prototype'] if a.cold_prototype else [binary,seed,'--cold-catalog-entry'] if a.cold_catalog_entry else [binary,seed,'--cold-part-defaults'] if a.cold_part_defaults else [binary,seed,'--cold-control-defaults'] if a.cold_control_defaults else [binary,seed,'--cold-matrix-setup'] if a.cold_matrix_setup else [binary,seed,'--cold-control-clear'] if a.cold_control_clear else [binary,seed,'--cold-host-setup'] if a.cold_host_setup else [binary,seed] if staged or a.cold_role else [binary,seed,resource_path],True)
   report['original_binary_sha256']=sha256(binary);report['seed_sha256']=sha256(seed);report['compiler']=subprocess.run(['c++','--version'],capture_output=True,text=True,check=True).stdout;report['original_library_sha256']={str(path.relative_to(a.original_build)):sha256(path)for path in libraries}
   report['source_stable']=initial=={str(x.relative_to(frozen)):sha256(x)for x in (frozen_files if a.cold_owner or a.cold_role or serial_replay else files)};require(report['source_stable'],'Source changed');report['shared_header_sha256']={name:sha256(Path(get_include())/'dsp_lab'/name)for name in ('runtime_memory.hpp','runtime_integer.hpp','words.hpp')}
 finally:
  report['scratch_removed']=scratch is None or not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
