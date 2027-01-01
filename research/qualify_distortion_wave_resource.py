"""TI2 Wave6 join of the existing decoded FilterTables owner and live evidence."""
import json
from pathlib import Path
from dsp_lab.provenance import sha256
from extract_effect_presets import require
from extract_distortion_common_word import recover
from extract_biquad_denominator import FIRMWARE_SHA256


def qualify(memory, context_path, atlas_path):
    context_path=Path(context_path);atlas_path=Path(atlas_path)
    context=json.loads(context_path.read_text())
    require(context['firmware_sha256']==FIRMWARE_SHA256 and context['status']=='complete' and
            context['scratch_removed'] and context['default_and_observed_golden_pcm_exact'] and
            context['unobserved_golden_pcm_exact'],'Unqualified original curve observations')
    require(len(context['rows'])==18,'Require the declared18-case observation')
    for key in ('golden_diagnostics','observer_diagnostics','unobserved_diagnostics'):
        require(context[key]['mmu_mappings']==2 and context[key]['emulator_faults']==0,'Invalid observer MMU/diagnostics')
    lines=atlas_path.read_text().splitlines()
    require(lines[0].startswith('VirionFilterTables '),'Unknown decoded atlas owner')
    read=lambda name:list(map(int,lines[lines.index(name)+1].split()))
    curve,gain,drive=read('shaperCurve'),read('shaperOutputGain'),read('hardInputGain')
    require(len(curve)==130 and len(gain)==len(drive)==9,'Incomplete decoded shaper owner')
    signed=lambda value:value-0x1000000 if value&0x800000 else value
    external=memory['EXTERNAL']
    require(curve==[signed(external[0x40082+i]) for i in range(130)] and
            gain==[signed(external[0x45452+i]) for i in range(9)] and
            drive==[signed(external[0x4541c+i]) for i in range(9)],'Decoded shaper owner differs from authenticated firmware')
    observations=[context['calibration_globals']]
    for row in context['rows']:
        case_path=context_path.parent/(row['id']+'.json');case=json.loads(case_path.read_text())
        require(case['status']=='qualified' and case['golden_pcm_exact'] and
                case['diagnostics']['mmu_mappings']==2 and case['diagnostics']['emulator_faults']==0 and
                not case['readback_mismatches'] and not case['final_readback_mismatches'],'Unqualified current-program observation')
        observations.append(row['globals'])
    for rows in observations:
        cells={}
        for line in rows:
            core,area,at,value=line.split();at=int(at,16)
            if area=='W' and 0x40082<=at<=0x40102:cells[int(core),at]=int(value,16)
        require(len(cells)==2*129 and all(value==external[at] for (_,at),value in cells.items()),'Current sine atlas differs from decoded owner')
    payload,recipe=recover(memory);result=bytearray(payload);masks=32+3*876
    # Only the129 actual reachable cells are supplied. All wider wave cells
    # remain unavailable. The runtime binds this same region from FilterTables,
    # rather than promoting a loader/reset image of all wave RAM to a resource.
    for i in range(64,193):
        result[32+3*i:32+3*i+3]=external[0x40042+i].to_bytes(3,'little');result[masks+i]=1
    recipe.update(wave_scope='129 reachable cells of the existing decoded FilterTables sine-atlas epoch; no wider wave-memory certification',context_sha256=sha256(context_path),filter_owner_sha256=sha256(atlas_path),live_cases=18,cores=2)
    return bytes(result),recipe
