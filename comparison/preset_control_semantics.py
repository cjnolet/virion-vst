#!/usr/bin/env python3
"""TI2-specific original control contrasts; DSP Lab owns execution and metrics.

Fresh authored synth controls, never a hardware or full-preset parity claim.
No installed plugin, device, firmware file or shared reference is modified.
"""
import argparse
import json
from pathlib import Path
import subprocess

import numpy as np
from dsp_lab.provenance import sha256, toolchain, write_json
from dsp_lab.metrics import harmonic_levels
from dsp_lab.waveform import read_wav, stats, compare
from dsp_lab.workspace import audio_workspace, run_case

from bank import decode_single
from calibrate_reference import sine_patch
from osc_filter_ablation import OVERRIDES, encode, current_single
from source_isolation import FIXED
from reference_diagnostics import check_reference_log

RATE, BLOCK, ENTRY, RELEASE, FRAMES = 48000, 256, 65536, 147456, 163840
WINDOW = (90112, 131072)
BASE = OVERRIDES | FIXED | {0:12, 17:32, 22:32, 36:16, 91:80,
                           175:64, 176:64, 188:64, 189:64}


def conditions(mode):
    if mode == 'distortion-spice-transfer':
        return [(f'spice-s{shape}-v{volume}-d{drive}-k{kind}',
                 {17:shape,33:0,36:64,91:volume,103:0,104:0,153:0,163:1,
                  213:0,228:kind,229:drive,257:0,258:0,275:0,282:0,
                  225:0,326:0,328:127,329:127,330:64,331:0},100)
                for shape in (0,127) for volume in (64,100,127)
                for drive in (0,64,127) for kind in (0,13,15,17,18,19,20,21,22,23,24,25)]
    if mode in ('distortion-spice-static','distortion-modern-static'):
        return [(f'distortion-spice-k{kind}',
                 {17:0,33:0,36:64,91:80,103:0,104:0,153:0,163:1,
                  213:0,228:kind,229:64,257:0,258:0,275:0,282:0,
                  225:0,326:0,328:127,329:127,330:64,331:0},100)
                for kind in ((0,20,21,22,23,24,25) if mode=='distortion-spice-static' else (0,13,15,17,18,19))]
    if mode == 'single-channel-volume':
        return [(f'channel-volume-{value}',{7:value,91:80,153:0},100)
                for value in (127,96,64,32,1)]
    if mode in ('single-balance','single-balance-source','single-balance-midi-source'):
        route={192:8,193:3,194:127} if mode.endswith('-source') else {}
        return [(f'balance-{value}',{8:value,91:80,153:0,504:1,505:0,506:127}|route,100)
                for value in (64,0,32,96,127)]
    if mode in ('cabinet-distortion-order','cabinet-distortion-order-all'):
        return [(f'cabinet-order-d{kind}-c{character}',
                 {17:0,33:0,36:64,91:80,103:0,104:0,153:0,163:1,
                  213:0,228:kind,229:64,257:0,258:0,275:0,
                  282:character,225:64 if character else 0,226:64,328:127},100)
                for kind in (range(26) if mode.endswith('-all') else (0,20,21,23,25))
                for character in (0,8)]
    if mode == 'distortion-dc-static':
        return [(f'distortion-static-k{kind}',
                 {17:0,33:0,36:64,91:100,103:0,104:0,153:0,163:1,
                  213:0,228:kind,229:127,257:0,258:0,275:0,282:0,328:127},100)
                for kind in range(5)]
    if mode == 'distortion-dc-live':
        # Matched selector step and half-cycle phase pairs discriminate a
        # memoryless odd curve from history-dependent DC rejection. Initial
        # selector is Off; the live event below selects the named type.
        return [(f'distortion-live-k{kind}-p{phase}',
                 {17:0,33:0,36:64,91:100,103:0,104:0,153:0,163:phase,
                  213:0,228:0,229:127,257:0,258:0,275:0,282:0,328:127},100)
                for kind in range(5) for phase in (1,65)]
    if mode == 'pilot':
        return [('neutral', {}, 100), ('neutral-repeat', {}, 100),
                ('matrix88-positive', {192:33,193:88,194:127},100),
                ('matrix-pan-positive', {192:33,193:3,194:127},100),
                ('panvel-min', {189:0},100), ('panvel-max', {189:127},100),
                ('shapevel-min', {175:0},100), ('shapevel-max', {175:127},100)]
    if mode == 'velocity':
        return [(f'{field}-d{depth}-v{velocity}', {field:depth} | ({33:127} if field==176 else {}), velocity)
                for field in (175,176,189) for depth in (0,32,64,96,127)
                for velocity in (1,32,64,100,127)]
    if mode == 'static-fx':
        return [('dry',{},100)] + [
            (f'phaser-m{mix}', {213:mix,214:64,215:64,216:64,217:64,218:64},100)
            for mix in (0,32,64,127)] + [
            (f'character-t{kind}-a{amount}',{282:kind,225:amount,226:64},100)
            for kind in range(9) for amount in (0,64,127)] + [
            (f'bank-t{kind}-m{mix}',{275:kind,276:mix,277:64,278:64,279:64,280:64,281:32},100)
            for kind in range(1,12) for mix in (0,127)]
    if mode == 'matrix88':
        cases=[]
        for mix in (0,64):
            common={33:mix,17:64,22:64,163:64}
            cases += [(f'mix{mix}-neutral',common,64),
                      (f'mix{mix}-neutral-repeat',common,64)]
            cases += [(f'mix{mix}-phase{phase}',common|{163:phase},64)
                      for phase in (0,1,32,48,80,96,127)]
            cases += [(f'mix{mix}-matrix88-d{depth}',common|{192:24,193:88,194:depth},64)
                      for depth in (0,32,64,96,127)]
        return cases
    if mode == 'matrix88-live':
        common={33:64,17:64,22:64,163:64,192:33,193:88,194:64}
        return [(name,common,64) for name in
                ('phase-live-neutral','phase-live-neutral-repeat','phase-live-matrix','phase-live-direct')]
    if mode == 'phaser-mix':
        return [(f'phaser-s{stage}-m{mix}',{212:stage,213:mix,214:64,215:0,216:64,217:64,218:0},100)
                for stage in (0,5) for mix in (0,127,16,32,48,64,80,96,112,126)]
    if mode == 'unison-lfo-phase':
        # No LFO-depth and singleton arms distinguish an actual inter-lane
        # phase control from an unrelated oscillator start or static gain.
        return [(f'unison{lanes+1}-pitchdepth{depth}-lfophase{phase}',
                 {504:lanes,505:0,506:127,507:phase,67:64,68:0,70:1,74:depth,75:64},100)
                for lanes in (0,1) for depth in (64,96) for phase in (0,64,96,127)]
    if mode == 'character-vintage3':
        # The earlier low-level source gave an exact dry null for type3.
        # Retain that result and test level/waveform dependence explicitly.
        return [(f'character3-shape{shape}-volume{volume}-type{kind}',
                 {17:shape,91:volume,282:kind,225:0,226:64},100)
                for shape in (32,64,127) for volume in (80,127) for kind in (0,3)]
    if mode == 'character3-cascade':
        return [(f'character3repeat-shape{shape}-type{kind}-repeat{repeat}',
                 {17:shape,91:80,282:kind,225:0,226:64},100)
                for shape in (64,127) for kind in (0,3) for repeat in (0,1)]
    if mode in ('control-smooth-live','control-smooth-observe'):
        return [(f'smooth-live-mode{mode}',{17:64,40:127,153:mode},100)
                for mode in (0,1,2,3,4,8,20)]
    if mode == 'control-smooth-startup':
        return [(f'smooth-{startup}-mode{mode}',{17:64,40:127,153:mode},100)
                for mode in (8,20) for startup in ('live','primed')]
    if mode == 'control-smooth-midi':
        return [(f'smooth-primed-mode{mode}-midicc',{17:64,40:127,153:mode},100)
                for mode in (0,1,2,3,4,8,20)]
    if mode == 'control-smooth-pan':
        return [(f'smooth-primed-mode{mode}-pancc',{17:64,10:64,153:mode},100)
                for mode in (0,1,2,3,4,8,20)]
    raise ValueError('Unknown declared mode')


def capture(args, identity, edits, velocity, *, final_readback=False):
    message=sine_patch();_,raw=decode_single(message);raw=bytearray(raw)
    controls=BASE | edits
    # The shared physical setters and their timing are identical for all arms.
    keys=sorted(set(BASE) | {192,193,194,175,176,189,213,214,215,216,217,218,
                            282,225,226,275,276,277,278,279,280,281} |
                {key for _,case,_ in conditions(args.mode) for key in case})
    for i,value in controls.items():raw[i]=value
    raw[240:250]=b'Ctl Probe '
    load_raw=bytearray(raw)
    primed=identity.startswith('smooth-primed-')
    if primed:load_raw[153]=0
    message=encode(load_raw,message)
    rows=['0 wheel 0 0','0 pressure 0 0','0 sustain 0 0','0 bend 0 0']
    rows += [f'{n*BLOCK} parameter {i} {load_raw[i]}' for n,i in enumerate(keys) if i not in (0,129)]
    if primed:
        assert max(int(row.split()[0]) for row in rows)<47104
        rows += [f'47104 parameter 153 {raw[153]}']
    if args.mode=='single-balance-midi-source':
        # Real MIDI CC8 and direct edit-buffer parameter8 are distinct ingress
        # paths. Keep the target patch/readbacks identical while testing CC8's
        # performance-controller source state before note-on.
        assert max(int(row.split()[0]) for row in rows)<47104
        rows += [f'47104 ti_cc 8 {raw[8]}']
    assert max(int(row.split()[0]) for row in rows)<ENTRY
    rows += [f'{ENTRY} note_on 65 {velocity}',f'{RELEASE} note_off 65 0']
    expected=bytearray(raw)
    live=identity.startswith(('phase-live-','smooth-live-','smooth-primed-','distortion-live-'))
    if live:
        # Identical addresses/timing across all arms. Change the existing
        # route's amount, or its identified direct parameter, during a note.
        # A second note discriminates note-on latching from a live reset.
        changes=({10:100} if identity.endswith('-pancc') else
                 {40:64} if identity.startswith(('smooth-live-','smooth-primed-')) else
                 {194:127 if identity=='phase-live-matrix' else 64,
                  163:77 if identity=='phase-live-direct' else 64})
        if identity.startswith('distortion-live-'):
            changes={228:int(identity.split('-')[2][1:])}
        rows=[row for row in rows if ' note_' not in row]
        rows += [f'{ENTRY} note_on 65 {velocity}']
        transport='ti_cc' if identity.endswith(('-midicc','-pancc')) else 'parameter'
        rows += [f'98304 {transport} {i} {value}' for i,value in changes.items()]
        rows += ['110592 note_off 65 0',f'114688 note_on 65 {velocity}',f'{RELEASE} note_off 65 0']
        rows.sort(key=lambda row:int(row.split()[0]))
        for i,value in changes.items():expected[i]=value
    with audio_workspace() as scratch:
        patch=scratch/'probe.syx';patch.write_bytes(message)
        tape=scratch/'events.tsv';tape.write_text('\n'.join(rows)+'\n')
        wav,log,state=(scratch/name for name in ('reference.wav','reference.log','state.syx'))
        receipt=dict(id=identity,edits=edits,velocity=velocity,
                     load_program_overrides={153:0} if primed else {},
                     delayed_smooth_mode_frame=47104 if primed else None,
                     patch_sha256=sha256(patch),events_sha256=sha256(tape),status='starting')
        if args.mode=='single-balance-midi-source':receipt['setup_midi_cc']={8:raw[8]}
        try:
            command=[args.reference,'render',args.firmware,patch,tape,RATE,FRAMES,BLOCK,wav,state]
            final_state=scratch/'final-state.syx'
            final_readback=(final_readback or live or args.mode in ('distortion-dc-static','distortion-spice-static','distortion-spice-transfer','distortion-modern-static')
                            or args.mode.startswith(('cabinet-distortion-order','single-'))
                            or getattr(args,'require_final_readback',False))
            if final_readback:command.append(final_state)
            with log.open('w') as stream:
                result=run_case(list(map(str,command)),stdout=stream,stderr=stream,timeout=120,check=False)
            # A separately declared diagnostic may inspect a silent control
            # condition's state. Keep the renderer's silence rejection and
            # explicitly exclude that observation from reference admission.
            silent_observation=(args.mode in ('control-smooth-observe','control-smooth-startup') and result.returncode==1 and
                                log.read_text(errors='replace').rstrip().endswith('Silent reference'))
            if result.returncode and not silent_observation:result.check_returncode()
            receipt['diagnostics']=check_reference_log(log,require_mmu=True)
            _,observed=decode_single(current_single(state.read_bytes(),'Ctl Probe'))
            mismatches={str(i):[a,b] for i,(a,b) in enumerate(zip(raw,observed)) if a!=b}
            receipt['readback_mismatches']=mismatches
            if mismatches:raise ValueError('Executed firmware readback differs')
            if final_readback:
                _,final_observed=decode_single(current_single(final_state.read_bytes(),'Ctl Probe'))
                final_mismatches={str(i):[a,b] for i,(a,b) in enumerate(zip(expected,final_observed)) if a!=b}
                receipt.update(final_readback_sha256=sha256(final_state),final_readback_mismatches=final_mismatches)
                if final_mismatches:raise ValueError('Final firmware readback differs')
            rate,audio=read_wav(wav)
            if rate!=RATE or audio.shape!=(FRAMES,2) or not np.isfinite(audio).all():
                raise ValueError('Invalid audio geometry/nonfinite result')
            receipt.update(status='silent_control_observation' if silent_observation else 'qualified',
                           renderer_exit=result.returncode,eligible_for_reference_comparison=not silent_observation,
                           readback_bytes=512,readback_sha256=sha256(state),
                           audio_sha256=sha256(wav),stats=stats(audio),
                           steady=stats(audio[slice(*WINDOW)]),
                           rms_per_channel=np.sqrt(np.mean(audio[slice(*WINDOW)]**2,axis=0)).tolist())
            if args.mode=='distortion-dc-live':
                receipt['dc_step_regions']={name:stats(audio[a:z]) for name,(a,z) in {
                    'before_edit':(90112,98304),'first64':(98304,98368),
                    'next192':(98368,98560),'next768':(98560,99328),
                    'next3072':(99328,102400),'late_first_note':(106496,110592),
                    'first_note_off':(110592,114688),'next_note_attack':(114688,118784),
                    'next_note_held':(131072,143360),'final_tail':(151552,163840)}.items()}
            if args.mode=='distortion-dc-static':
                # Descriptive harmonic/DC evidence, with no fitted frequency,
                # gain or polarity. The failed live phase-inversion control
                # does not support interpreting those pairs as odd/even taps.
                receipt['static_regions']={name:stats(audio[a:z]) for name,(a,z) in {
                    'attack':(ENTRY,WINDOW[0]),'steady':WINDOW,
                    'pre_release':(WINDOW[1],RELEASE),'tail':(151552,FRAMES)}.items()}
                receipt['harmonics']={
                    'frequency_hz':440*2**((65-69)/12),
                    'levels_dbfs_by_channel':[harmonic_levels(audio,440*2**((65-69)/12),RATE,
                        start_frame=WINDOW[0],stop_frame=WINDOW[1],max_harmonics=10,channel=channel)
                        for channel in (0,1)],
                    'scope':'Nominal MIDI65 projection; descriptive only, not an exact transfer or DC-rejection identification.'}
        except Exception as error:
            receipt.update(status='failed',error=str(error),log=log.read_text(errors='replace') if log.exists() else '')
            write_json(args.output/(identity+'.json'),receipt)
            raise
    receipt.update(scratch_removed=not scratch.exists(),audio_retained=False)
    write_json(args.output/(identity+'.json'),receipt)
    return receipt,audio


def main():
    global RATE
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference',type=Path,required=True)
    parser.add_argument('--firmware',type=Path,required=True)
    parser.add_argument('--calibration',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--mode',choices=('pilot','velocity','static-fx','matrix88','matrix88-live','phaser-mix','unison-lfo-phase','character-vintage3','character3-cascade','control-smooth-live','control-smooth-observe','control-smooth-startup','control-smooth-midi','control-smooth-pan','distortion-dc-live','distortion-dc-static','cabinet-distortion-order','single-channel-volume','single-balance','single-balance-source','single-balance-midi-source'),required=True)
    parser.add_argument('--sample-rate',type=int,choices=(44100,48000),default=48000)
    args=parser.parse_args()
    RATE=args.sample_rate
    args.reference=args.reference.resolve();args.firmware=args.firmware.resolve()
    args.output=args.output.resolve();args.output.mkdir(exist_ok=False,parents=True)
    calibration=json.loads(args.calibration.read_text())
    assert calibration['passed'] and calibration['reference_binary_sha256']==sha256(args.reference)
    assert calibration['firmware_sha256']==sha256(args.firmware)
    plan=conditions(args.mode)
    protocol=dict(question='Recover authored static/velocity/unknown receiver control response in original TI2 firmware',
                  reference_sha256=sha256(args.reference),firmware_sha256=sha256(args.firmware),
                  calibration_sha256=sha256(args.calibration),recipe_sha256=sha256(Path(__file__)),
                  dsp_lab=toolchain(),rate=RATE,block=BLOCK,frames=FRAMES,note_on=ENTRY,note_off=RELEASE,
                  steady_window=WINDOW,base_controls=BASE,conditions=plan,
                  gates='Two MMUs, zero DSP faults, exact512-byte current program, finite audio. All clipping retained.',
                  silence_policy=('Explicit control-state observation only: retain renderer Silent reference exit1, inspect state, exclude from reference comparison admission.'
                                  if args.mode in ('control-smooth-observe','control-smooth-startup') else 'Renderer silence rejection is a failed reference; no waiver.'),
                  scope='Original controlled responses only; no fitted gain/alignment, native or physical hardware parity claim.',
                  completed=[],nonqualified_conditions=[],status='running')
    write_json(args.output/'protocol.json',protocol)
    baseline=None;phaser_endpoints={};group_baselines={}
    try:
        for identity,edits,velocity in plan:
            receipt,audio=capture(args,identity,edits,velocity)
            if baseline is None:baseline=audio
            receipt['versus_first_condition']=compare(baseline,audio,RATE)
            receipt['exact_to_first_condition']=bool(np.array_equal(baseline,audio))
            if args.mode in ('unison-lfo-phase','character-vintage3','character3-cascade'):
                group=((edits[504],edits[74]) if args.mode=='unison-lfo-phase' else (edits[17],edits[91]))
                if group not in group_baselines:group_baselines[group]=audio
                receipt['versus_group_first_condition']={
                    'group':group,'exact':bool(np.array_equal(group_baselines[group],audio)),
                    'metrics':compare(group_baselines[group],audio,RATE)}
                if args.mode=='character3-cascade':
                    receipt['lifetime_regions_versus_dry']={name:{
                        'exact':bool(np.array_equal(group_baselines[group][a:z],audio[a:z])),
                        'metrics':compare(group_baselines[group][a:z],audio[a:z],RATE)}
                        for name,(a,z) in {'before_note':(0,ENTRY),'attack':(ENTRY,WINDOW[0]),
                            'steady':WINDOW,'pre_release':(WINDOW[1],RELEASE),'release':(RELEASE,FRAMES)}.items()}
            if args.mode=='phaser-mix':
                stage,mix=edits[212],edits[213]
                if mix in (0,127):phaser_endpoints[stage,mix]=audio
                else:
                    # Predeclared hypothesis: Phaser shares the recovered TI
                    # piecewise equal-power mix. No fitted gains or alignment.
                    center=0x5a7efa/8388608.
                    coordinate=((2*mix-126) if mix>=126 else mix)/64.-1
                    dry,wet=((center-(1-center)*coordinate,center+center*coordinate)
                             if coordinate<0 else (center-center*coordinate,center+(1-center)*coordinate))
                    prediction=dry*phaser_endpoints[stage,0]+wet*phaser_endpoints[stage,127]
                    actual=audio[slice(*WINDOW)];predicted=prediction[slice(*WINDOW)]
                    error=float(np.max(np.abs(actual-predicted)))
                    receipt['mix_hypothesis']={'dry_weight':dry,'wet_weight':wet,
                        'steady_max_abs_error':error,'threshold':1e-6,'pass':error<=1e-6,
                        'metrics':compare(actual,predicted,RATE)}
            if args.mode in ('matrix88-live','control-smooth-live','control-smooth-observe','control-smooth-startup','control-smooth-midi','control-smooth-pan'):
                receipt['regions_versus_first_condition']={
                    name:{'exact':bool(np.array_equal(baseline[a:z],audio[a:z])),
                          'metrics':compare(baseline[a:z],audio[a:z],RATE)}
                    for name,(a,z) in {'before_edit':(ENTRY,98304),'edit_transition':(98304,100352),'held_after_edit':(100352,110080),
                                       'next_note':(118784,143360)}.items()}
            write_json(args.output/(identity+'.json'),receipt)
            protocol['completed'].append(identity)
            if not receipt['eligible_for_reference_comparison']:protocol['nonqualified_conditions'].append(identity)
            write_json(args.output/'protocol.json',protocol)
            print(identity,receipt['steady']['rms_dbfs'],receipt['rms_per_channel'],flush=True)
        protocol['status']='complete'
    except Exception as error:
        protocol.update(status='failed',error=str(error))
        raise
    finally:
        write_json(args.output/'protocol.json',protocol)


if __name__=='__main__':main()
