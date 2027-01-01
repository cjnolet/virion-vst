#!/usr/bin/env python3
"""Qualify startup-owned Light cells against live observations and an independent firmware graph."""
import argparse,json,subprocess,importlib.util
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract,require
from extract_canonical_startup import recover as startup_resource
from extract_distortion_classic_word import recover,control_resource
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_distortion_primary_resource import resource as primary_resource


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('firmware','original-source','original-build','context','output'):
        parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--ubsan',action='store_true');args=parser.parse_args()
    require(not args.output.exists(),'Use a fresh receipt');root=Path(__file__).resolve().parents[1]
    require(sha256(args.firmware)==FIRMWARE_SHA256,'Unknown firmware')
    context=json.loads(args.context.read_text())
    require(context['status']=='complete' and context['firmware_sha256']==FIRMWARE_SHA256 and
            context['default_and_observed_golden_pcm_exact'] and context['unobserved_golden_pcm_exact'] and
            len(context['rows'])==18,'Unqualified live ownership observations')
    for row in context['rows']:
        case=json.loads((args.context.parent/(row['id']+'.json')).read_text())
        require(case['status']=='qualified' and case['golden_pcm_exact'] and not case['readback_mismatches'] and
                not case['final_readback_mismatches'] and case['diagnostics']['mmu_mappings']==2 and
                case['diagnostics']['emulator_faults']==0,'Invalid current-program observation')
    cache=args.original_build/'CMakeCache.txt';cache_text=cache.read_text()
    require('DSP56K_FORCE_INTERPRETER:BOOL=ON' in cache_text and 'DSP56300_DEBUGGER:BOOL=OFF' in cache_text,'Require matching interpreter archives')
    stores,loader,origin=startup_resource(args.firmware.read_bytes());_,_,memory,_=extract(args.firmware.read_bytes())
    report=dict(scope='Startup-owned Light graph1 only, independently seeded original MMU,19 observed scenes on two DSPs; ordinary activation not claimed',
                firmware_sha256=FIRMWARE_SHA256,context_sha256=sha256(args.context),reference_cache_sha256=sha256(cache),
                original_curve_feedback=False,runs=[],source_sha256={str(p.relative_to(root)):sha256(p) for p in [Path(__file__),root/'research/check_distortion_static_ownership.cpp',root/'comparison/reference/distortion_classic_word_check.cpp',root/'include/virion/ti2_canonical_startup.hpp']})
    def run(name,command,original=False):
        command=list(map(str,command));result=subprocess.run(command,capture_output=True,text=True,timeout=300)
        report['runs'].append(dict(name=name,command=command,exit=result.returncode,stdout=result.stdout,stderr=result.stderr));print(name,result.returncode,flush=True)
        require(result.returncode==0 and not result.stderr,name+' failed')
        if original:
            spec=importlib.util.spec_from_file_location('diagnostics',root/'comparison/reference_diagnostics.py');module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
            log=scratch/'original.log';log.write_text(result.stdout);diagnostics=module.check_reference_log(log)
            require(result.stdout.count('MMU based DSP memory setup successful')==1 and diagnostics['emulator_faults']==0 and 'Entering DEBUG mode' not in result.stdout,'Invalid original MMU/diagnostics')
            report['runs'][-1]['diagnostics']=diagnostics
    try:
        with audio_workspace() as scratch:
            seed=scratch/'seed'
            with seed.open('w') as stream:
                for area,at,value in stores:stream.write(f'{(1,2,0)[area]:x} {at:x} {value:x}\n')
            loader_path=scratch/'loader.vbcs';loader_path.write_bytes(loader);observations=scratch/'observations.tsv';lines=[]
            for rows in [context['calibration_globals']]+[row['globals'] for row in context['rows']]:
                for line in rows:
                    core,area,at,value=line.split();at=int(at,16)
                    if (area=='D' and 0x4535b<=at<=0x4575c) or (area=='W' and 0x40082<=at<=0x40102):lines.append(f'{at:x} {value}')
            require(len(lines)==19*2*(1026+129),'Incomplete physical observations');observations.write_text('\n'.join(lines)+'\n')
            flags=['-std=c++17','-Wall','-Wextra','-Werror','-pedantic','-O2','-I'+str(root/'include'),'-I'+str(get_include()),'-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            if args.ubsan:flags+=['-fsanitize=undefined','-fno-sanitize-recover=all']
            owner=scratch/'owner';curve=scratch/'owned-light.txt'
            run('owner-build',['c++',*flags,root/'research/check_distortion_static_ownership.cpp','-o',owner])
            run('owner',[owner,loader_path,observations,curve]);words=[int(line,16) for line in curve.read_text().splitlines()]
            require(len(words)==1026 and all(0<=word<=0xffffff for word in words),'Invalid native-owned Light row')
            payload,recipe=recover(memory);payload=bytearray(payload);masks=32+3*(4*1026+9+4*9)
            for i,word in enumerate(words):
                if payload[masks+i]:require(int.from_bytes(payload[32+3*i:32+3*i+3],'little')==word,'Native owner changed an immutable populated curve word')
                payload[32+3*i:32+3*i+3]=word.to_bytes(3,'little');payload[masks+i]=1
            resource=scratch/'primary-light.bin';resource.write_bytes(payload);controls=scratch/'controls.bin';controls.write_bytes(control_resource(memory))
            report.update(resource_sha256=sha256(resource),seed_sha256=sha256(seed),loader_sha256=sha256(loader_path),observations_sha256=sha256(observations),
                          native_owner_binary_sha256=sha256(owner),owned_light_sha256=sha256(curve),remaining_unknown_words=payload[masks:].count(0),prior_recipe=recipe)
            cpu=args.original_source/'source/cpu/dsp56300/source';libs=args.original_build/'dsp';binary=scratch/'original'
            archives=[libs/'dsp56kEmu/libdsp56kEmu.a',libs/'dsp56kBase/libdsp56kBase.a',libs/'asmjit/libasmjit.a']
            report['libraries_sha256']={str(p.relative_to(args.original_build)):sha256(p) for p in archives}
            run('original-build',['c++',*flags,'-DDSP56K_FORCE_INTERPRETER','-DDSP56300_DEBUGGER=0','-DASMJIT_STATIC','-isystem',cpu,'-isystem',cpu/'asmjit/src',root/'comparison/reference/distortion_classic_word_check.cpp',*archives,'-lpthread','-o',binary])
            report['original_binary_sha256']=sha256(binary)
            run('original',[binary,seed,resource,controls,'--light-graph'],True)
            run('original-dry',[binary,seed,resource,controls,'--primary-dry'],True)
            bundle=scratch/'primary-v2.bin';bundle_payload,bundle_recipe=primary_resource(memory,words);bundle.write_bytes(bundle_payload)
            prefix=32+len(control_resource(memory));require(bundle_payload[prefix:prefix+len(payload)]==payload,'Runtime bundle differs from independently qualified Light words')
            content=scratch/'Content';content.mkdir();(content/'ti2-distortion-primary.bin').write_bytes(bundle_payload)
            report['primary_v2_sha256']=sha256(bundle);report['primary_v2_recipe']=bundle_recipe
            for stem,arguments in [('ti2_distortion_primary_stream',[resource,controls]),('ti2_distortion_primary_runtime',[bundle,content])]:
                source=root/'tests'/(stem+'_test.cpp');native=scratch/stem
                report.setdefault('native_sources_sha256',{})[str(source.relative_to(root))]=sha256(source)
                run(stem+'-build',['c++',*flags,source,root/'tests/allocation_probe.cpp','-o',native])
                run(stem+'-synthetic',[native]);run(stem+'-actual',[native,*arguments])
            report['primary_headers_sha256']={str(source.relative_to(root)):sha256(source) for source in (root/'include/virion').glob('ti2_distortion_primary_*.hpp')}

    finally:
        report['scratch_removed']=not scratch.exists();write_json(args.output,report)

if __name__=='__main__':main()
