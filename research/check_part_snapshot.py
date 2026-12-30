#!/usr/bin/env python3
"""Qualify actual canonical TI2 loader/startup stages."""
import argparse,subprocess,importlib.util,importlib.metadata,json
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import require,extract
from extract_primary_control_receivers import recover as primary_resource
from extract_lfo_control import recover as lfo_resource
from extract_part_control import recover as envelope_resource
from extract_noise_color import recover as noise_resource
from extract_canonical_startup import recover
from extract_biquad_denominator import FIRMWARE_SHA256

def main():
 p=argparse.ArgumentParser(description=__doc__)
 for key in ('firmware','original-source','original-build','output'):p.add_argument('--'+key,type=Path,required=True)
 p.add_argument('--ubsan',action='store_true');a=p.parse_args();require(not a.output.exists(),'Use fresh receipt');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unknown firmware');root=Path(__file__).resolve().parents[1];stores,resource,origin=recover(a.firmware.read_bytes())
 files=[root/x for x in ('include/virion/ti2_canonical_memory.hpp','include/virion/ti2_canonical_note_flush.hpp','include/virion/ti2_canonical_control_registers.hpp','include/virion/ti2_canonical_control_tables.hpp','include/virion/ti2_canonical_startup.hpp','comparison/reference/part_snapshot_check.cpp','research/check_part_snapshot.py','include/virion/ti2_part_snapshot.hpp','include/virion/ti2_note_owner.hpp','include/virion/ti2_arpeggiator.hpp','include/virion/ti2_matrix_target.hpp','include/virion/ti2_matrix_primary_receivers.hpp','tests/ti2_part_snapshot_test.cpp','include/virion/ti2_physical_note_control.hpp','include/virion/ti2_canonical_control_receivers.hpp','include/virion/ti2_canonical_matrix_routes.hpp','include/virion/ti2_matrix_word_source.hpp','include/virion/ti2_matrix_source_receivers.hpp','include/virion/ti2_primary_control_receivers.hpp','include/virion/ti2_lfo_control_owner.hpp','include/virion/ti2_program_frame.hpp','research/extract_canonical_startup.py','tests/ti2_canonical_startup_test.cpp','include/virion/ti2_canonical_resources.hpp','include/virion/ti2_linked_allocation.hpp')];initial={str(x.relative_to(root)):sha256(x)for x in files};origin.pop('scope',None);report=dict(**origin,scope='Actual561EC snapshot with active real CB4 pending rows and both real physical-note branches',ubsan=a.ubsan,runs=[],source_sha256=initial,dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')));scratch=None
 try:
  with audio_workspace() as scratch:
   seed=scratch/'seed'
   with seed.open('w')as f:
    for area,at,value in stores:f.write(f'{(1,2,0)[area]:x} {at:x} {value:x}\n')
   resource_path=scratch/'loader.vbcs';resource_path.write_bytes(resource)
   _,_,memory,_=extract(a.firmware.read_bytes());primary,metadata=primary_resource(memory);lfo,lfo_metadata=lfo_resource(memory);envelope,_,envelope_metadata=envelope_resource(memory);require(metadata==lfo_metadata==envelope_metadata,'Metadata differs');paths=[]
   for name,data in [('primary',primary),('metadata',metadata),('lfo',lfo),('envelope',envelope),('noise',noise_resource(memory)[0])]:
    path=scratch/name;path.write_bytes(data);paths.append(path)
   report['private_resource_sha256']={path.name:sha256(path)for path in paths}
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp';binary=scratch/'original';flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']+(['-O1','-fsanitize=undefined','-fno-sanitize-recover=all']if a.ubsan else['-O2'])
   def run(name,cmd,original=False):
    r=subprocess.run(list(map(str,cmd)),capture_output=True,text=True,timeout=300);report['runs'].append(dict(name=name,command=list(map(str,cmd)),exit=r.returncode,stdout=r.stdout,stderr=r.stderr));print(name,r.returncode,r.stdout,r.stderr,flush=True);require(r.returncode==0 and not r.stderr,name+' failed')
    if original:
     spec=importlib.util.spec_from_file_location('diagnostics',root/'comparison/reference_diagnostics.py');d=importlib.util.module_from_spec(spec);spec.loader.exec_module(d);log=scratch/'original.log';log.write_text(r.stdout);require(r.stdout.count('MMU based DSP memory setup successful')==1,'Genuine MMU required');report['runs'][-1]['diagnostics']=d.check_reference_log(log)
   run('original-build',['c++',*flags,'-DNDEBUG','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/part_snapshot_check.cpp',libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary]);run('original',[binary,seed,resource_path,*paths],True)
   native=scratch/'native';run('native-build',['c++',*flags,root/'tests/ti2_part_snapshot_test.cpp',root/'tests/allocation_probe.cpp','-o',native]);run('native-contract',[native]);report['native_binary_sha256']=sha256(native)
   report['original_binary_sha256']=sha256(binary);report['seed_sha256']=sha256(seed);report['compiler']=subprocess.run(['c++','--version'],capture_output=True,text=True,check=True).stdout;report['original_library_sha256']={str(path.relative_to(a.original_build)):sha256(path)for path in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
   report['source_stable']=initial=={str(x.relative_to(root)):sha256(x)for x in files};require(report['source_stable'],'Source changed');report['shared_header_sha256']={name:sha256(Path(get_include())/'dsp_lab'/name)for name in ('runtime_memory.hpp','runtime_integer.hpp','words.hpp')}
 finally:
  report['scratch_removed']=scratch is None or not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
