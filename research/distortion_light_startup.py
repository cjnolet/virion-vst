"""TI2-specific native initialization of the complete Light lookup neighborhood."""
import json
from pathlib import Path
from dsp_lab.provenance import sha256
from extract_effect_presets import require
from extract_canonical_startup import recover
from extract_biquad_denominator import FIRMWARE_SHA256


def prepare(firmware, context_path, scratch, flags, run):
    root=Path(__file__).resolve().parents[1];context_path=Path(context_path)
    context=json.loads(context_path.read_text())
    require(context['status']=='complete' and context['firmware_sha256']==FIRMWARE_SHA256 and
            context['default_and_observed_golden_pcm_exact'] and context['unobserved_golden_pcm_exact'] and
            len(context['rows'])==18,'Unqualified live Light observations')
    for name in ('golden_diagnostics','observer_diagnostics','unobserved_diagnostics'):
        require(context[name]['mmu_mappings']==2 and context[name]['emulator_faults']==0,'Invalid observed MMU/diagnostics')
    for row in context['rows']:
        case=json.loads((context_path.parent/(row['id']+'.json')).read_text())
        require(case['status']=='qualified' and case['golden_pcm_exact'] and not case['readback_mismatches'] and
                not case['final_readback_mismatches'] and case['diagnostics']['mmu_mappings']==2 and
                case['diagnostics']['emulator_faults']==0,'Invalid current-program observation')
    stores,payload,origin=recover(firmware);loader=scratch/'loader.vbcs';loader.write_bytes(payload)
    observations=scratch/'observations.tsv';lines=[]
    for rows in [context['calibration_globals']]+[row['globals'] for row in context['rows']]:
        for line in rows:
            core,area,at,value=line.split();at=int(at,16)
            if (area=='D' and 0x4535b<=at<=0x4575c) or (area=='W' and 0x40082<=at<=0x40102):lines.append(f'{at:x} {value}')
    require(len(lines)==19*2*(1026+129),'Incomplete physical observations');observations.write_text('\n'.join(lines)+'\n')
    source=root/'research/check_distortion_static_ownership.cpp';binary=scratch/'owner';curve=scratch/'owned-light.txt'
    run('owner-build',['c++',*flags,source,'-o',binary]);run('owner',[binary,loader,observations,curve])
    words=[int(line,16) for line in curve.read_text().splitlines()]
    require(len(words)==1026 and all(0<=word<=0xffffff for word in words),'Invalid native-owned Light row')
    return words,stores,dict(firmware_sha256=FIRMWARE_SHA256,context_sha256=sha256(context_path),
        loader_sha256=sha256(loader),observations_sha256=sha256(observations),native_owner_binary_sha256=sha256(binary),
        native_owner_source_sha256=sha256(source),native_owner_header_sha256=sha256(root/'include/virion/ti2_canonical_startup.hpp'),
        owned_light_sha256=sha256(curve),owner_scope='Actual fresh OsTIrus MMU allocation and ordered native loader/heap/control/code/compiler/template stages; no missing-read fill or universal hardware-memory claim')
