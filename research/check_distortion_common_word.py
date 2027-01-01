#!/usr/bin/env python3
"""Qualify additional common-body distortion instruction boundaries."""
import argparse,subprocess,json,importlib.metadata,sys,os,shutil
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_distortion_classic_word import recover,control_resource
from extract_distortion_common_word import recover as recover_common
from extract_distortion_common_resource import resource as common_bus_resource
from extract_distortion_rate_resource import resource as modern_reducer_resource
from extract_distortion_spice_resource import resource as spice_resource
from extract_distortion_legacy_rate_resource import resource as legacy_reducer_resource
from extract_distortion_legacy_common_resource import resource as legacy_common_resource
from extract_distortion_primary_resource import resource as primary_resource
from qualify_distortion_wave_resource import qualify as wave_resource
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_main_graph_plan import recover as main_graph_rows,resource as main_graph_resource
def main():
 p=argparse.ArgumentParser(description=__doc__)
 for n in ('firmware','original-source','original-build','output'):p.add_argument('--'+n,type=Path,required=True)
 p.add_argument('--light',action='store_true',help='test Light1 in only-MPC mode with an explicit v2 --primary-resource')
 p.add_argument('--primary-resource',type=Path)
 p.add_argument('--wave-shaper',action='store_true',help='test Wave6 in only-MPC mode using --primary graph controls and --filter-atlas')
 p.add_argument('--wave-stream',action='store_true',help='qualify Wave6 with the existing decoded sine-atlas owner')
 p.add_argument('--wave-context',type=Path);p.add_argument('--filter-atlas',type=Path)
 p.add_argument('--primary',action='store_true',help='use immutable Soft2/Medium3 in the only-MPC cohort')
 p.add_argument('--spice',action='store_true',help='use the spice20..25 resource in the only-MPC cohort')
 p.add_argument('--legacy-common-stream',action='store_true',help='qualify Digital5/Rectifier7 streams, excluding mutable Wave Shaper6')
 p.add_argument('--legacy-common',action='store_true',help='use Digital5/Rectifier7 in the only-MPC cohort')
 p.add_argument('--legacy-reducers',action='store_true',help='use old reducer/filter8..11 in the only-MPC cohort');p.add_argument('--legacy-rate-context',type=Path)
 p.add_argument('--modern-reducers',action='store_true',help='use the modern reducer resource in the only-MPC cohort')
 p.add_argument('--only-mpc',action='store_true',help='run only the real MPC wrapper cohort, without repeating original/native component checks');p.add_argument('--mpc-sdk',type=Path);p.add_argument('--envelopes',type=Path,help='existing private native-envelope prerequisite for MPC controls');p.add_argument('--ubsan',action='store_true');p.add_argument('--common-stream',action='store_true');p.add_argument('--ordinary-playback',action='store_true');p.add_argument('--live-context',type=Path);p.add_argument('--epoch',type=int,default=0);p.add_argument('--core',type=int,choices=(0,1),default=0);a=p.parse_args();require(not a.output.exists(),'Use a fresh receipt');root=Path(__file__).resolve().parents[1]
 if a.light and (not a.primary or not a.only_mpc or not a.primary_resource or a.wave_shaper or a.wave_stream):p.error('--light requires --primary --only-mpc --primary-resource and excludes wave modes')
 if a.primary_resource and not a.primary:p.error('--primary-resource requires --primary')
 if a.wave_shaper and (not a.primary or not a.only_mpc or not a.filter_atlas or a.wave_stream):p.error('--wave-shaper requires --primary --only-mpc --filter-atlas and excludes --wave-stream')
 if a.wave_stream and (not a.wave_context or not a.filter_atlas or a.only_mpc or a.ordinary_playback or a.legacy_common_stream or a.legacy_common or a.primary or a.legacy_reducers or a.modern_reducers or a.spice):p.error('--wave-stream requires --wave-context and --filter-atlas and excludes other families/ordinary/MPC modes')
 if a.wave_stream:a.common_stream=True
 if a.primary and (not a.only_mpc or a.legacy_common or a.legacy_common_stream or a.legacy_reducers or a.modern_reducers or a.spice):p.error('--primary requires --only-mpc and excludes other families')
 if a.legacy_common and (not a.only_mpc or not a.legacy_rate_context or a.spice or a.modern_reducers or a.legacy_reducers or a.legacy_common_stream):p.error('--legacy-common requires --only-mpc and --legacy-rate-context and excludes other families')
 if a.legacy_common_stream and (a.only_mpc or a.ordinary_playback or a.live_context or not a.legacy_rate_context):p.error('--legacy-common-stream requires --legacy-rate-context and excludes ordinary/MPC/live-wave modes')
 if a.legacy_common_stream:a.common_stream=True
 if a.spice and (not a.only_mpc or a.modern_reducers):p.error('--spice requires --only-mpc and excludes --modern-reducers')
 if a.modern_reducers and not a.only_mpc:p.error('--modern-reducers requires --only-mpc')
 if a.legacy_reducers and (not a.only_mpc or not a.legacy_rate_context or a.spice or a.modern_reducers):p.error('--legacy-reducers requires --only-mpc and --legacy-rate-context and excludes other families')
 if a.only_mpc and (not a.ordinary_playback or not a.mpc_sdk):p.error('--only-mpc requires --ordinary-playback and --mpc-sdk')
 if a.mpc_sdk and not a.envelopes:p.error('--envelopes is required by the MPC controls')
 sys.path.insert(0,str(root/'comparison'));from reference_diagnostics import check_reference_log
 require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware');_,_,memory,origin=extract(a.firmware.read_bytes());payload,recipe=recover(memory)
 if a.ordinary_playback:a.common_stream=True
 if not a.common_stream and a.live_context is None:p.error('--live-context is required for the broad legacy/common cohort')
 report=dict(**origin,scope='Additional common56B80 inner instruction boundaries; explicit resources and controls; no automatic/full-preset claim',runs=[],dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
 if a.spice:report['scope']='Actual MPC class-wrapper spice20..25 resource, rate, MIDI, state and allocation cohort; original reference not run'
 if a.modern_reducers:report['scope']='Actual MPC class-wrapper modern reducer18/19 resource, rate, MIDI, state and allocation cohort; original reference not run'
 if a.legacy_reducers:report['scope']='Actual MPC class-wrapper old reducer/filter8..11 resource/rate/MIDI/state/allocation cohort; original reference not run';report['legacy_rate_context_sha256']=sha256(a.legacy_rate_context)
 if a.legacy_common_stream:report['scope']='Digital5/Rectifier7 exact nested original and native stream/ordinary runtime; full-preset and mutable Wave Shaper excluded'
 if a.legacy_common_stream:report['legacy_common_sources_sha256']={str(q.relative_to(root)):sha256(q) for q in [*(root/'include/virion').glob('ti2_distortion_legacy_common_*.hpp'),root/'include/virion/ti2_distortion_legacy_part.hpp',root/'tests/ti2_distortion_legacy_common_fixture.hpp',root/'research/extract_distortion_legacy_common_resource.py']}
 if a.legacy_common:report['scope']='Actual MPC class-wrapper Digital5/Rectifier7 resource/rate/MIDI/state/allocation cohort; original reference not run';report['legacy_rate_context_sha256']=sha256(a.legacy_rate_context)
 if a.wave_stream:report['scope']='Wave6 exact original graph/sample stream and decoded-atlas Effects/Engine runtime; full-preset parity not claimed'
 if a.primary:report['scope']='Actual MPC class-wrapper Soft2/Medium3 resource/rate/MIDI/state/allocation cohort; original reference not run'
 if a.wave_shaper:report['scope']='Actual MPC class-wrapper Wave6 with existing primary-controls/filter-atlas resource owners, rate/MIDI/state/allocation cohort; original reference not run'
 if a.light:report['scope']='Actual MPC class-wrapper Light1 with native startup-owned v2 primary resource, rate/MIDI/state/allocation cohort; original reference not run'
 report['cohort']='mpc-light1-playback-native-v1' if a.light else 'mpc-wave6-playback-native-v1' if a.wave_shaper else 'scoped-wave6-decoded-atlas-v1' if a.wave_stream else 'mpc-primary-playback-native-v1' if a.primary else 'mpc-legacy-common-playback-native-v1' if a.legacy_common else 'scoped-legacy-common-stream-5-7-static-v1' if a.legacy_common_stream else 'mpc-legacy-reducer-playback-native-v1' if a.legacy_reducers else 'mpc-spice-playback-native-v1' if a.spice else 'mpc-modern-reducer-playback-native-v1' if a.modern_reducers else 'mpc-common-playback-native-v1' if a.only_mpc else 'scoped-common-playback-12-17-modern-main-v1' if a.ordinary_playback else 'scoped-common-stream-12-17-static-v1' if a.common_stream else 'broad-live-common-v1'
 cache=a.original_build/'CMakeCache.txt'
 require(cache.is_file(),'Reference build must retain its CMakeCache provenance')
 cache_text=cache.read_text()
 require('DSP56K_FORCE_INTERPRETER:BOOL=ON' in cache_text and 'DSP56300_DEBUGGER:BOOL=OFF' in cache_text,
         'Require the qualified FORCE_INTERPRETER, DEBUGGER=0 archive cohort')
 report['reference_backend']='not_run' if a.only_mpc else 'matching_FORCE_INTERPRETER'
 report['reference_cache_sha256']=sha256(cache)
 report['driver_sha256']=sha256(Path(__file__))
 report['cohort_policy']=dict(seed=700070,frames=64,selectors=[6] if a.wave_stream else [5,7] if a.legacy_common_stream else list(range(12,18)) if a.common_stream else [5,6,7,12,13,14,15,16,17],
     retained_vectors_per_selector=8192,exact_words=True,fitted_gain=False,fitted_delay=False,
     broad_rng_unchanged=not a.common_stream,mutable_wave_required=not a.common_stream)
 if a.only_mpc:report['cohort_policy']=dict(native_only=True,original_vectors_run=0,selectors=[1] if a.light else [6] if a.wave_shaper else [2,3] if a.primary else [5,7] if a.legacy_common else list(range(8,12)) if a.legacy_reducers else list(range(20,26)) if a.spice else [18,19] if a.modern_reducers else list(range(12,18)))
 def run(name,cmd,original=False,env=None):
  r=subprocess.run([str(x) for x in cmd],capture_output=True,text=True,timeout=240,env=env);report['runs'].append(dict(name=name,exit=r.returncode,stdout=r.stdout,stderr=r.stderr,command=[str(x) for x in cmd]));print(name,r.returncode,flush=True)
  if r.returncode:raise RuntimeError(name)
  if original and (r.stdout.count('MMU based DSP memory setup successful')!=1 or r.stderr):raise RuntimeError('Unqualified MMU/diagnostics')
  if original:
   log=scratch/'diagnostics.log';log.write_text(r.stdout+r.stderr);diagnostics=check_reference_log(log);notices=[line.strip() for line in r.stdout.splitlines() if 'mmu' in line.lower() or 'fallback' in line.lower()];require(notices==['MemoryBuffer@213: MMU based DSP memory setup successful'] and 'Entering DEBUG mode' not in r.stdout and diagnostics['emulator_faults']==0,'Unqualified original execution');diagnostics['mmu_mappings']=1;report['runs'][-1]['diagnostics']=diagnostics
 try:
  with audio_workspace() as scratch:
   resource=scratch/'classic.bin';resource.write_bytes(payload);seed=scratch/'seed';controls=scratch/'controls.bin';controls.write_bytes(control_resource(memory))
   common=scratch/'common.bin';commonPayload,commonRecipe=(wave_resource(memory,a.wave_context,a.filter_atlas) if a.wave_stream else recover_common(memory,a.live_context,a.epoch,a.core));common.write_bytes(commonPayload);report['common_recipe']=commonRecipe;report['common_resource_sha256']=sha256(common)
   bus=scratch/'common-bus.bin'
   if a.ordinary_playback:
    payload,bus_recipe=(primary_resource(memory) if a.primary else legacy_common_resource(memory,json.loads(a.legacy_rate_context.read_text())) if a.legacy_common else legacy_reducer_resource(memory,json.loads(a.legacy_rate_context.read_text())) if a.legacy_reducers else spice_resource(memory) if a.spice else modern_reducer_resource(memory) if a.modern_reducers else common_bus_resource(memory))
    if a.primary_resource:payload=a.primary_resource.read_bytes();bus_recipe=dict(scope='Explicit caller-supplied native primary resource; decoded by the actual C++ wrapper',resource_sha256=sha256(a.primary_resource))
    bus.write_bytes(payload);report['bus_resource_sha256']=sha256(bus);report['bus_recipe']=bus_recipe
    content=scratch/'Content';content.mkdir();(content/('ti2-distortion-primary.bin' if a.primary else 'ti2-distortion-legacy-common.bin' if a.legacy_common else 'ti2-distortion-legacy-rate.bin' if a.legacy_reducers else 'ti2-distortion-spice.bin' if a.spice else 'ti2-distortion-rate.bin' if a.modern_reducers else 'ti2-distortion-common.bin')).write_bytes(payload)
   if a.wave_shaper:shutil.copy2(a.filter_atlas,content/'ti2-filter.tables');report['wave_filter_owner_sha256']=sha256(a.filter_atlas)
   if a.wave_stream:
    wave_bus=scratch/'primary-bus.bin';wave_bus.write_bytes(primary_resource(memory)[0]);wave_content=scratch/'Content';wave_content.mkdir();shutil.copy2(wave_bus,wave_content/'ti2-distortion-primary.bin');shutil.copy2(a.filter_atlas,wave_content/'ti2-filter.tables');report['wave_sources_sha256']={str(q.relative_to(root)):sha256(q) for q in [*(root/'include/virion').glob('ti2_distortion_wave_*.hpp'),root/'include/virion/ti2_distortion_legacy_common_stream.hpp',root/'research/qualify_distortion_wave_resource.py']}
   if a.legacy_common_stream:
    legacy_bus=scratch/'legacy-common.bin';legacy_payload,legacy_recipe=legacy_common_resource(memory,json.loads(a.legacy_rate_context.read_text()));legacy_bus.write_bytes(legacy_payload);report['legacy_common_resource_sha256']=sha256(legacy_bus);report['legacy_common_recipe']=legacy_recipe;report['legacy_rate_context_sha256']=sha256(a.legacy_rate_context)
   graph=scratch/'main-graph.bin';graph.write_bytes(main_graph_resource(main_graph_rows(memory)))
   with seed.open('w') as f:
    for area,name in enumerate(('P','X','Y')):
     for at,w in memory[name].items():f.write(f'{area:x} {at:x} {w:x}\n')
    for at,w in memory['EXTERNAL'].items():f.write(f'0 {at:x} {w:x}\n')
   cpu=a.original_source/'source/cpu/dsp56300/source';libs=a.original_build/'dsp'
   flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
   extra=['-O2','-fsanitize=undefined','-fno-sanitize-recover=all'] if a.ubsan else ['-O2'];source=root/'comparison/reference/distortion_common_word_check.cpp';binary=scratch/'check'
   report['libraries_sha256']={str(q.relative_to(a.original_build)):sha256(q) for q in (libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a')}
   if not a.only_mpc:
    run('original-build',['c++',*flags,*extra,'-DDSP56K_FORCE_INTERPRETER','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',source,libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a','-lpthread','-o',binary])
    report['source_sha256']=sha256(source);report['binary_sha256']=sha256(binary);report['resource_sha256']=sha256(resource);report['recipe']=recipe
    report['driver_sha256']=sha256(Path(__file__));report['extractor_sha256']=sha256(root/'research/extract_distortion_common_word.py');report['controls_sha256']=sha256(controls);report['headers_sha256']={n:sha256(root/'include/virion'/n) for n in ('ti2_distortion_common_word.hpp','ti2_distortion_classic_word.hpp','ti2_distortion_classic_controls.hpp','ti2_distortion_classic_graph.hpp','ti2_distortion_common_stream.hpp','ti2_distortion_common_resource.hpp','ti2_distortion_common_runtime.hpp','effects.hpp','engine.hpp','extended_effects.hpp','ti2_word_output_resources.hpp','ti2_word_output_runtime.hpp','ti2_word_output_plan.hpp')}
    run('original-test',[binary,seed,controls,common,*(['--wave-stream'] if a.wave_stream else ['--legacy-common-stream'] if a.legacy_common_stream else ['--ordinary-playback'] if a.ordinary_playback else ['--common-stream'] if a.common_stream else [])],True)

   for stem in (() if a.only_mpc else ('ti2_distortion_wave_stream','ti2_distortion_wave_runtime') if a.wave_stream else ('ti2_distortion_legacy_common_stream','ti2_distortion_legacy_common_runtime') if a.legacy_common_stream else ('ti2_distortion_common_runtime','ti2_distortion_common_stream') if a.ordinary_playback else ('ti2_distortion_common_stream',) if a.common_stream else ('ti2_distortion_common_graph','ti2_distortion_classic_word','ti2_distortion_classic_graph','ti2_word_output','ti2_analog_boost_word','ti2_character_cabinet','ti2_character_widener')):
    native=scratch/stem;source=root/'tests'/(stem+'_test.cpp');report.setdefault('native_sources_sha256',{})[stem]=sha256(source);run(stem+'-build',['c++',*flags,*extra,source,root/'tests/allocation_probe.cpp','-o',native]);args=[resource,controls,common] if stem=='ti2_distortion_wave_stream' else [wave_bus,a.filter_atlas,wave_content] if stem=='ti2_distortion_wave_runtime' else [resource,controls,common] if stem=='ti2_distortion_legacy_common_stream' else [legacy_bus] if stem=='ti2_distortion_legacy_common_runtime' else [bus,content] if stem=='ti2_distortion_common_runtime' else [controls,common] if stem=='ti2_distortion_common_stream' else [resource,controls,common,graph] if stem=='ti2_distortion_common_graph' else [resource,controls,graph] if stem=='ti2_distortion_classic_graph' else [resource] if stem=='ti2_distortion_classic_word' else [graph] if stem=='ti2_word_output' else [];run(stem+'-test',[native,*args])
    if stem=='ti2_distortion_common_graph':run(stem+'-synthetic-contract-test',[native])
   if a.ordinary_playback and a.mpc_sdk:
    report['mpc_policy']=dict(host_rates=[44100,48000,96000],missing_resource_host_rates=[48000],isolated_missing_resource_host_rate=48000,block=128,retained_blocks=24,selectors=[1] if a.light else [6] if a.wave_shaper else [2,3] if a.primary else [5,7] if a.legacy_common else list(range(8,12)) if a.legacy_reducers else list(range(20,26)) if a.spice else [18,19] if a.modern_reducers else list(range(12,18)),note=60,velocity=100,no_gain_or_delay_fit=True)
    shutil.copy2(a.envelopes,content/'ti2-envelope.tables');report['mpc_envelopes_sha256']=sha256(a.envelopes)
    (content/'Presets').mkdir()
    report['mpc_factory_banks_sha256']={}
    for bank in (root/'presets/ti-edm').glob('EDM-Soundbank-*.mid'):
     shutil.copy2(bank,content/'Presets'/bank.name);report['mpc_factory_banks_sha256'][bank.name]=sha256(bank)
    native=scratch/'mpc-common';source=root/'tests/mpc_common_distortion_test.cpp'
    report.setdefault('native_sources_sha256',{})['mpc_common_distortion']=sha256(source)
    report['mpc_source_sha256']=sha256(root/'mpc/Virion/src/Virion.cpp')
    run('mpc-common-build',['c++',*flags,*extra,'-I'+str(a.mpc_sdk/'framework'),source,root/'tests/allocation_probe.cpp','-o',native])
    report['mpc_binary_sha256']=sha256(native)
    env=os.environ.copy();env['MPC_PLUGIN_FOLDER']=str(scratch)
    run('mpc-common-test',[native,*(['--light'] if a.light else ['--wave-shaper'] if a.wave_shaper else ['--primary'] if a.primary else ['--legacy-common'] if a.legacy_common else ['--legacy-reducers'] if a.legacy_reducers else ['--spice'] if a.spice else ['--modern-reducers'] if a.modern_reducers else [])],env=env)
    empty=scratch/'missing';empty.mkdir();shutil.copytree(content/'Presets',empty/'Content/Presets');shutil.copy2(a.envelopes,empty/'Content/ti2-envelope.tables');env['MPC_PLUGIN_FOLDER']=str(empty)
    run('mpc-common-missing-test',[native,*(['--light'] if a.light else ['--wave-shaper'] if a.wave_shaper else ['--primary'] if a.primary else ['--legacy-common'] if a.legacy_common else ['--legacy-reducers'] if a.legacy_reducers else ['--spice'] if a.spice else ['--modern-reducers'] if a.modern_reducers else []),'--missing'],env=env)
    if a.light:
     old=scratch/'old-primary';shutil.copytree(empty,old);(old/'Content/ti2-distortion-primary.bin').write_bytes(primary_resource(memory)[0]);env['MPC_PLUGIN_FOLDER']=str(old)
     run('mpc-light-old-primary',[native,'--light','--missing'],env=env)
    if a.wave_shaper:
     for label,retained in [('missing-atlas','ti2-distortion-primary.bin'),('missing-controls','ti2-filter.tables')]:
      folder=scratch/label;shutil.copytree(empty,folder);shutil.copy2(content/retained,folder/'Content'/retained);env['MPC_PLUGIN_FOLDER']=str(folder)
      run('mpc-wave-'+label,[native,'--wave-shaper','--missing'],env=env)



 finally:
  report['scratch_removed']=not scratch.exists();a.output.parent.mkdir(parents=True,exist_ok=True);write_json(a.output,report)
if __name__=='__main__':main()
