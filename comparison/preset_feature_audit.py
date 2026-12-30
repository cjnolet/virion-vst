#!/usr/bin/env python3
"""Audit Virion activation against an acquired, closed user-preset corpus.

No device connection, reference render, audio output, fitting, CPU comparison,
installation or shared-corpus mutation. Uses DSP Lab provenance and workspace.
The C++ consumer owns TI selectors, bank ordering and feature expectations.
"""
import argparse
from collections import Counter
import json
import os
from pathlib import Path, PurePosixPath
import shutil
import subprocess

from dsp_lab.provenance import sha256, write_json
from dsp_lab.signals import time_axis, tone
from dsp_lab.workspace import audio_workspace

ROOT=Path(__file__).resolve().parents[1]
MODULES=('character','equalizer','distortion','filter_bank','chorus','phaser','delay','reverb','atomizer')


def checked(path, digest, size=None):
    path=Path(path).resolve()
    if not path.is_file() or sha256(path)!=digest or (size is not None and path.stat().st_size!=size):
        raise ValueError(f'Corpus provenance mismatch: {path}')
    return path


def summarize(path):
    groups={}
    for line in path.read_text().splitlines():
        row=json.loads(line);g=groups.setdefault(row['group'],dict(occurrences=0,excluded=0,loaded=0,
            mapping_error_presets=0,snapshot_difference_presets=0,serialization_difference_presets=0,
            engine_difference_presets=0,nonfinite_fx_bus=0,unsupported_source_legs=0,unsupported_destination_legs=0,
            static_requested=Counter(),wet_work_observed=Counter(),no_wet_work=Counter(),snapshot_fields=Counter(),engine_fields=Counter(),mapping_fields=Counter(),unexpected_wet_work=Counter(),unmapped_nonzero=Counter(),input_dependencies=Counter(),material_engine_clamps=Counter(),chorus_zero_ingress=0,matrix_source_active_legs=Counter(),chorus_upstream_distortion_controls=0))
        g['occurrences']+=1
        if row['excluded']:g['excluded']+=1;continue
        g['loaded']+=1
        for key,field in [('mapping_error_presets','mapping_errors'),('snapshot_difference_presets','snapshot_differences'),
                          ('serialization_difference_presets','serialization_differences'),('engine_difference_presets','engine_field_differences')]:
            g[key]+=bool(row[field])
        g['snapshot_fields'].update(row['snapshot_differences']);g['engine_fields'].update(row['engine_field_differences']);g['mapping_fields'].update(row['mapping_errors'])
        for offset,_ in row.get('unmapped_nonzero',[]):g['unmapped_nonzero'][str(offset)]+=1
        for name in ('atomizer_selected','input_follower_selected','direct_external_fm_requested'):
            if row.get(name):g['input_dependencies'][name]+=1
        for name,source,engine in row.get('engine_field_values',[]):
            if name=='cutoffHz' and source>18000 and engine==18000:g['material_engine_clamps'][name]+=1
        if (row['static_fx_wanted_mask']&16 and not row['fx_wet_work_mask']&16
                and row.get('chorus_nonzero_ingress_frames')==0):g['chorus_zero_ingress']+=1
        for source,count in row.get('matrix_source_active_legs',[]):g['matrix_source_active_legs'][str(source)]+=count
        if (row.get('chorus_distortion_bypass_ingress',-1)>0 and row.get('chorus_distortion_bypass_work',-1)>0
                and row.get('chorus_distortion_restored_ingress',-1)==0 and row.get('chorus_distortion_restored_work',-1)==0):
            g['chorus_upstream_distortion_controls']+=1
        g['nonfinite_fx_bus']+=not row['fx_bus_finite']
        g['unsupported_source_legs']+=row['unsupported_matrix_source_legs']
        g['unsupported_destination_legs']+=row['unsupported_matrix_destination_legs']
        for i,name in enumerate(MODULES):
            requested=bool(row['static_fx_wanted_mask']&(1<<i));worked=bool(row['fx_wet_work_mask']&(1<<i))
            if requested:g['static_requested'][name]+=1
            if worked:g['wet_work_observed'][name]+=1
            if requested and not worked:g['no_wet_work'][name]+=1
            if worked and not requested:g['unexpected_wet_work'][name]+=1
    return groups


def run(args):
    output=args.output.resolve();output.mkdir(parents=True,exist_ok=False)
    manifest_path=args.manifest.resolve();manifest=json.loads(manifest_path.read_text());root=manifest_path.parent
    if not manifest.get('transfer_complete') or not manifest.get('remote_closed'):raise ValueError('Closed complete snapshot required')
    snapshot_path=checked(manifest['snapshot_receipt'],manifest['snapshot_receipt_sha256'])
    snapshot=json.loads(snapshot_path.read_text())
    if snapshot.get('status')!='complete' or not snapshot.get('remote_closed'):raise ValueError('Snapshot is not closed')
    for drive in snapshot['drives']:
        if drive['status']=='ready':checked(snapshot_path.parent/drive['archive_path'],drive['archive_sha256'],drive['archive_bytes'])
    edm=manifest['edm_receipt'];edm_path=checked(edm['path'],edm['sha256']);edm_receipt=json.loads(edm_path.read_text())
    checked(edm_receipt['archive'],edm_receipt['archive_sha256'])
    if not edm_receipt.get('connection_closed') or not edm_receipt.get('network_transfer_complete_before_import'):
        raise ValueError('EDM transfer not closed')
    sources={f['id']:f for f in manifest['files']}
    for f in sources.values():
        if f.get('local_path'):checked(f['local_path'],f['sha256'],f['bytes'])
    programs=sorted(manifest['programs'],key=lambda p:(p['source_group']!='EDM',sources[p['file_id']]['source_path'],p['program_ordinal']))
    for p in programs:
        if p['kind']!='ti512_single':raise ValueError(f'Explicit native/legacy disposition needed: {p["id"]}')
        checked(root/p['original_message'],p['original_message_sha256'],p['bytes'])
    resources=json.loads(args.resources.read_text())
    for resource in resources.values():checked(resource['path'],resource['sha256'],resource['bytes'])
    receipt=dict(schema='virion-preset-feature-audit-v4',source_revision=subprocess.check_output(['git','rev-parse','HEAD'],cwd=ROOT,text=True).strip(),
                 manifest_sha256=sha256(manifest_path),snapshot_sha256=sha256(snapshot_path),source_occurrences=len(programs),
                 unique_payloads=len({p['content_sha256'] for p in programs}),scope='pilot' if args.limit else 'all_snapshot_occurrences',
                 sample_rate=48000,block_frames=32,fx_bus_settle_frames=8192,fx_bus_probe_frames=256,fx_bus_signal='DSP Lab tones200/2000/8000Hz; peaks.01/.004/.002 left,.007/.003/.001 right;240-frame repeated period',
                 meaning='Activation and state audit; injected FX bus is not a reference/whole-patch sonic or CPU comparison',
                 corpus_freshness='Acquired snapshot only; no new device read',resource_sha256={k:v['sha256'] for k,v in resources.items()})
    scratch=None
    try:
        with audio_workspace() as temporary:
            scratch=Path(temporary);drive=scratch/'Samsung USB';plugin=drive/'VST2 Plugins/FreqHeads - VST - Virion'
            content=plugin/'Content';content.mkdir(parents=True)
            for name,resource in resources.items():
                relative=PurePosixPath(name)
                if relative.is_absolute() or '..' in relative.parts:raise ValueError('Unsafe resource name')
                target=content.joinpath(*relative.parts);target.parent.mkdir(parents=True,exist_ok=True)
                target.symlink_to(Path(resource['path']).resolve())
            for f in sources.values():
                if f['source_group']=='User' and f.get('local_path'):
                    relative=PurePosixPath(f['source_path'])
                    if '..' in relative.parts or relative.parts[:2]!=('Virion','Patches'):raise ValueError('Unsafe user source path')
                    target=drive.joinpath(*relative.parts);target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(f['local_path'],target)
            input_list=scratch/'inputs.tsv'
            input_list.write_text(''.join(f"{p['id']}\t{p['source_group']}\t{(root/p['original_message']).resolve()}\n" for p in programs))
            timestamps=time_axis(48000,240)
            left=tone(timestamps,200,.01)+tone(timestamps,2000,.004)+tone(timestamps,8000,.002)
            right=tone(timestamps,200,.007)+tone(timestamps,2000,.003)+tone(timestamps,8000,.001)
            signal=scratch/'preset_audit_stimulus.hpp'
            signal.write_text('inline constexpr std::array<virion::Stereo,240> presetAuditStimulus{{\n'+
                              ''.join('{'+format(float(l),'.17g')+','+format(float(r),'.17g')+'},\n' for l,r in zip(left,right))+'}};\n')
            receipt['stimulus_header_sha256']=sha256(signal)
            binary=scratch/'preset-feature-audit';flags=json.loads(args.compiler.read_text())+[f'-I{scratch}']
            # Compiler JSON is an existing argv recipe containing flags only.
            command=[*flags,str(ROOT/'tests/preset_feature_audit.cpp'),'-o',str(binary)]
            with (output/'compile.log').open('w') as log:subprocess.run(command,cwd=ROOT,stdout=log,stderr=subprocess.STDOUT,check=True)
            receipt['compiler_argv']=command;receipt['binary_sha256']=sha256(binary)
            env=dict(os.environ,MPC_PLUGIN_FOLDER=str(plugin))
            command=[str(binary),str(input_list),str(output/'programs.jsonl')]+([str(args.limit)] if args.limit else [])
            with (output/'run.log').open('w') as log:
                result=subprocess.run(command,cwd=ROOT,env=env,stdout=log,stderr=subprocess.STDOUT)
            receipt['exit']=result.returncode
            if (output/'programs.jsonl').exists():receipt['groups']=summarize(output/'programs.jsonl')
            groups=receipt.get('groups',{})
            receipt['checked_mapping_and_state_pass']=result.returncode==0 and bool(groups) and all(not any(g[k] for k in ('mapping_error_presets','snapshot_difference_presets',
                'serialization_difference_presets','nonfinite_fx_bus')) for g in groups.values())
            receipt['audited_admission_complete']=result.returncode==0 and bool(groups) and all(not (g['no_wet_work'] or g['unsupported_source_legs'] or
                g['unsupported_destination_legs'] or g['material_engine_clamps']) for g in groups.values())
            receipt['admission_limit']='Wet-work counters identify executed code, not TI2 sonic fidelity. Character Analog Boost is not instrumented by this counter and requires its separate resource readiness check; missing observed work is reviewed per selector and ingress.'

            result.check_returncode()
    finally:
        receipt['scratch_removed']=scratch is not None and not scratch.exists()
        # Hash the complete native header closure, not just the Engine/importer
        # entrypoints: control helpers and serialization are part of this audit.
        source_paths={ROOT/f for f in ('tests/preset_feature_audit.cpp','comparison/preset_feature_audit.py',
            'scripts/configure_mpc.py','mpc/Virion/src/Virion.cpp','mpc/Virion/src/Parameters.hpp','mpc/Virion/parameters.json')}
        source_paths.update((ROOT/'include/virion').rglob('*.hpp'))
        source_paths.update((ROOT/'mpc/Virion/src').rglob('*.hpp'))
        receipt['source_sha256']={str(p.relative_to(ROOT)):sha256(p) for p in sorted(source_paths)}
        write_json(output/'receipt.json',receipt)
    print(json.dumps(receipt.get('groups',{}),indent=2))
    if not receipt['checked_mapping_and_state_pass'] or (args.require_fully_active and not receipt['audited_admission_complete']):
        raise SystemExit(2)



if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--manifest',type=Path,required=True);parser.add_argument('--resources',type=Path,required=True)
    parser.add_argument('--compiler',type=Path,required=True);parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--limit',type=int,default=0)
    parser.add_argument('--require-fully-active',action='store_true',help='also fail for selected but unobserved processors, unsupported routes or material carrier clamps')
    run(parser.parse_args())
