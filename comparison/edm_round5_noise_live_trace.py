"""Virion TI2 Noise Color live-call join using an explicitly pinned auxiliary DSP Lab capture API."""
import argparse
import collections
import difflib
import json
import os
import re
import subprocess
from pathlib import Path

from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace, run_case
from dsp_lab.waveform import read_wav, stats, compare
from bank import decode_single
from calibrate_reference import calibrate, sine_patch
from osc_filter_ablation import OVERRIDES, current_single, encode
from reference_diagnostics import check_reference_log
from source_isolation import FIXED

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT/'private/edm-parity-round5-root'
SITES = [0x4fdf8,0x4fe0e,0x4fe55,0x503d5,0x503ec,0x503f6,0x5040d]
REGS = 'R0 R1 R2 R4 R5 R6 M2 M6 SSH X0 X1 Y0 Y1 SR'.split()


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--attempt',default='')
    parser.add_argument('--source',choices=['noise','classic-probe'],default='noise')
    parser.add_argument('--notes',type=int,nargs='+',default=[69],choices=range(128))
    parser.add_argument('--unison',type=int,default=0,choices=range(6))
    parser.add_argument('--colors',type=int,nargs='+',choices=range(128))
    parser.add_argument('--filter-input',action='store_true')
    args=parser.parse_args()
    if args.attempt and not all(c.isalnum() or c=='-' for c in args.attempt):parser.error('invalid attempt')
    suffix='-'+args.attempt if args.attempt else ''
    sites=[0xaa0,0xade] if args.filter_input else SITES
    frames=67584 if args.filter_input else 73728
    install=67328 if args.filter_input else 65536
    held=[66560,67584] if args.filter_input else [67584,69632]
    capacity=4096 if args.filter_input else 2048
    code_ranges=[(0xa92,0xaf1)] if args.filter_input else [(0x4fdf2,0x4fe9a),(0x503b0,0x5040f)]
    old = ROOT.parent/'virion-drift-followup-20/private/ti2-drift-followup-20/worker013'
    plan, sealed = [json.loads((old/f).read_text()) for f in ('plan.json','result.json')]
    source = old/'shared-writers-observer.cpp'
    assert sha256(source) == plan['source_sha256']
    closure = {k:v for k,v in sealed['external_artifact_hashes'].items() if k.endswith(('.a','dsp56300_capture.hpp'))}
    assert all(sha256(Path(k)) == v for k,v in closure.items())
    assert plan['capture_api_commit'] == '333e0b7dbccbe781d5378777154a42330b11c510'
    text = source.read_text()
    start = text.index('  dsp_lab::Dsp56300CaptureSpec s;')
    end = text.index('return s;',start)+len('return s;')
    spec = '''  dsp_lab::Dsp56300CaptureSpec s;s.pc=pc;
  s.additional_nop_sites={0x4fe0e,0x4fe55,0x503d5,0x503ec,0x503f6,0x5040d};
  s.capacity=2048;s.capture_execution_counters=true;s.request_precision=true;
  s.precision_ranges={{0x4fdf2,0x4fe94},{0x503b0,0x5040f}};
  s.registers24={dsp56k::Reg_R0,dsp56k::Reg_R1,dsp56k::Reg_R2,dsp56k::Reg_R4,dsp56k::Reg_R5,dsp56k::Reg_R6,dsp56k::Reg_M2,dsp56k::Reg_M6,dsp56k::Reg_SSH,dsp56k::Reg_X0,dsp56k::Reg_X1,dsp56k::Reg_Y0,dsp56k::Reg_Y1,dsp56k::Reg_SR};
  s.registers56={dsp56k::Reg_A,dsp56k::Reg_B};
  s.memory={{dsp56k::MemArea_X,0x4c000,64},{dsp56k::MemArea_Y,0xc00,64},{dsp56k::MemArea_X,0xc00,64},
    {dsp56k::MemArea_Y,0x4856e,1},{dsp56k::MemArea_X,0x484b7,1},{dsp56k::MemArea_Y,0x55fd9,1},
    {dsp56k::MemArea_X,0,3},{dsp56k::MemArea_Y,0,3},
    {dsp56k::MemArea_P,0x4fdf2,0xa8},{dsp56k::MemArea_P,0x503b0,0x5f}};
  s.context_samplers={{nullptr,hostFrame},{nullptr,hostCall},{nullptr,startupStage}};return s;'''
    if args.filter_input:
        spec=spec.replace('s.additional_nop_sites={0x4fe0e,0x4fe55,0x503d5,0x503ec,0x503f6,0x5040d};','s.additional_nop_sites={0xade};')
        spec=spec.replace('s.capacity=2048;','s.capacity=4096;')
        spec=spec.replace('s.precision_ranges={{0x4fdf2,0x4fe94},{0x503b0,0x5040f}};','s.precision_ranges={{0xa00,0xaf1}};')
        spec=spec.replace('{dsp56k::MemArea_P,0x4fdf2,0xa8},{dsp56k::MemArea_P,0x503b0,0x5f}','{dsp56k::MemArea_P,0xa92,0x5f}')
    changed = text[:start]+spec+text[end:]
    old_sites = '0x925u,0x932u,0x4fe83u,0x4fdf8u,0x4fe0eu,0x4fe35u,0x4fe55u'
    assert old_sites in changed
    changed = changed.replace(old_sites,','.join(hex(s)+'u' for s in sites))
    patch = OUT/('noise-live-observer'+suffix+'.patch')
    patch.write_text(''.join(difflib.unified_diff(text.splitlines(True),changed.splitlines(True),
                                               fromfile='qualified-worker013.cpp',tofile='noise-live-observer.cpp')))
    config = json.loads((OUT/'campaign.json').read_text())
    previous = json.loads(Path(config['reference_manifest']).read_text())
    reference = Path.home()/'Documents/New project 2/virion-mpc/private/osc-filter-parity-20261219/reference'
    firmware = Path.home()/'Documents/New project 2/virion-mpc/private/ostirus/Access Virus TI.bin'
    assert sha256(reference) == previous['reference_binary_sha256'] and sha256(firmware) == previous['firmware_sha256']
    result = OUT/('noise-live-trace'+suffix+'.json')
    assert not result.exists()
    report = dict(scope=__doc__,script_sha256=sha256(Path(__file__)),adapter_origin_sha256=sha256(source),
                  adapter_patch_sha256=sha256(patch),auxiliary_capture_api_commit=plan['capture_api_commit'],
                  auxiliary_closure_sha256=closure,consumer_pin_unchanged='f0ea53cee4b6d337cccb13ffe4402716fb00cd16',
                  reference_sha256=sha256(reference),firmware_sha256=sha256(firmware),sites=sites,rows=[])
    report['source_profile']=args.source
    report.update(notes=args.notes,unison_raw=args.unison,filter_input=args.filter_input,
                  geometry=dict(rate=48000,block=256,frames=frames,install=install,held=held))
    write_json(result,report)
    with audio_workspace() as build:
        try:
            generated = build/'shared-writers-observer.cpp';generated.write_text(changed)
            commands=[]
            for receipt in json.loads((old/'build-receipts.json').read_text()):
                command=[a.replace(str(old),str(build)) for a in receipt['argv']]
                with (build/f'build-{len(commands)}.log').open('w') as stream:
                    run_case(command,stdout=stream,stderr=subprocess.STDOUT,timeout=180,check=True)
                commands.append(command)
            executable=build/'shared-writers-observer'
            report.update(build_commands=commands,binary_sha256=sha256(executable),generated_source_sha256=sha256(generated))
            clean_env={k:v for k,v in os.environ.items() if not k.startswith(('VIRION_NOP_','VIRION_PROGRAM_READBACK','VIRION_SNAPSHOT','VIRION_PASSIVE'))}
            with audio_workspace() as calibration:
                report['sealed_calibration']=calibrate(reference,firmware,calibration/'sealed',require_mmu=True)
                report['auxiliary_calibration']=calibrate(executable,firmware,calibration/'auxiliary',require_mmu=True)
            report['calibration_scratch_removed']=not calibration.exists()
            template=sine_patch();name,raw=decode_single(template);raw=bytearray(raw)
            for i,v in {**OVERRIDES,**FIXED,0:12,36:0,37:127,40:127,91:100}.items():raw[i]=v
            raw[504]=args.unison
            if args.source=='classic-probe':raw[36],raw[37]=64,1
            archive=ROOT.parent/'virion-phase-round6/private/ti2-functional-phase-round6/worker003/baseline/observed/program-frame65792-dsp0.hex'
            original_words=[int(x,16) for x in archive.read_text().split()]
            report['archived_program_sha256']=sha256(archive)
            expected_code=[0x200 if a in sites else original_words[a] for lo,hi in code_ranges for a in range(lo,hi)]
            for color in (args.colors or ([64] if args.source=='classic-probe' else [32,64,96])):
                row=dict(color_raw=color)
                with audio_workspace() as work:
                    try:
                        intended=bytearray(raw);intended[39]=color
                        patch_file=work/'patch.syx';patch_file.write_bytes(encode(intended,template))
                        events=work/'events.tsv';events.write_text('0 wheel 0 0\n0 pressure 0 0\n0 sustain 0 0\n0 bend 0 0\n'+
                            ''.join(f'65536 note_on {n} 100\n' for n in args.notes)+
                            ('' if args.filter_input else ''.join(f'69632 note_off {n} 0\n' for n in args.notes)))
                        row.update(patch_sha256=sha256(patch_file),events_sha256=sha256(events),processes={})
                        for label,binary in [('sealed',reference),('untouched',executable),('observed',executable)]:
                            wav=work/(label+'.wav');state=work/(label+'.syx');log=work/(label+'.log')
                            command=[binary,'render',firmware,patch_file,events,'48000',str(frames),'256',wav]
                            env=dict(clean_env)
                            if label=='sealed':command.append(state)
                            else:env.update(VIRION_PROGRAM_READBACK_FRAME='65536',VIRION_PROGRAM_READBACK_PATH=str(state))
                            if label=='observed':env.update(VIRION_NOP_TAP_PC=f'{sites[0]:x}',VIRION_NOP_TAP_PREFIX=str(work/'trace'),VIRION_NOP_TAP_INSTALL_FRAME=str(install))
                            with log.open('w') as stream:run_case(command,env=env,stdout=stream,stderr=subprocess.STDOUT,timeout=180,check=True)
                            diagnostics=check_reference_log(log,require_mmu=True)
                            _,actual=decode_single(current_single(state.read_bytes(),name));assert actual==intended
                            row['processes'][label]=dict(audio_sha256=sha256(wav),diagnostics=diagnostics,current_program_values=512)
                            if label!='sealed':assert sha256(wav)==row['processes']['sealed']['audio_sha256'],'audio observer/closure differs from sealed original'
                        log=(work/'observed.log').read_text()
                        receipts=re.findall(r'NOP_TAP cpu=(\d+) installed=(\d+) hits=(\d+)',log)
                        assert len(receipts)==2
                        row['cpus']={}
                        for cpu,installed,hits in receipts:
                            assert installed=='1'
                            trace=work/f'trace-dsp{cpu}.jsonl';records=[json.loads(l) for l in trace.read_text().splitlines()]
                            assert len(records)==int(hits)<capacity
                            assert all(r['words'][201:]==expected_code for r in records),'live program drift beyond declared hooks'
                            counts={hex(s):sum(r['observed_pc']-1==s for r in records) for s in sites}
                            contexts=collections.Counter(tuple(dict(zip(REGS,r['registers24']))[k] for k in ('R0','R1','R4'))
                                                         for r in records if r['observed_pc']-1==0x4fdf8)
                            pending=None;errors=[];joined=unsupported=0;different_history=0;witness=None
                            for record in records:
                                site=record['observed_pc']-1
                                if site in (0x503d5,0x503f6):
                                    assert pending is None
                                    pending=record
                                elif site in (0x503ec,0x5040d):
                                    assert pending is not None
                                    entry=dict(zip(REGS,pending['registers24']))
                                    exit_regs=dict(zip(REGS,record['registers24']))
                                    assert entry['R0']==exit_regs['R0'] and entry['SSH']==exit_regs['SSH']
                                    if entry['R6']!=0xc00:
                                        unsupported+=1;pending=None;continue
                                    signed=lambda x:x-0x1000000 if x&0x800000 else x
                                    low=pending['observed_pc']-1==0x503d5
                                    gain,feedback=signed(entry['Y0']),signed(entry['Y1'])
                                    previous_input=signed(entry['X0'])
                                    accumulator=pending['registers56'][1]
                                    if accumulator&(1<<55):accumulator-=1<<56
                                    previous_output=(2*accumulator)>>24 # ASR already executed before this NOP.
                                    different_history+=previous_output!=signed(entry['X1'])
                                    inputs=list(map(signed,pending['words'][128:192]));outputs=list(map(signed,record['words'][128:192]))
                                    for x,y in zip(inputs,outputs):
                                        expected=(gain*(x+(previous_input if low else -previous_input))+feedback*previous_output)//0x400000
                                        expected=max(-0x800000,min(0x7fffff,expected));errors.append(y-expected)
                                        previous_input,previous_output=x,y
                                    if witness is None:witness=dict(entry=entry,low=low,input_prefix=inputs[:8],output_prefix=outputs[:8])
                                    joined+=1;pending=None
                            assert pending is None
                            row['cpus'][cpu]=dict(records=len(records),hits=int(hits),site_counts=counts,trace_sha256=sha256(trace),
                                                  source_contexts=[dict(r0=k[0],r1=k[1],r4=k[2],calls=v) for k,v in sorted(contexts.items())],
                                                  recurrence_join=dict(calls=joined,unsupported_buffer_calls=unsupported,samples=len(errors),
                                                                       max_abs_lsb=max(map(abs,errors)) if errors else None,
                                                                       coefficient_seed_differs_from_history_calls=different_history,witness=witness),
                                                  first_by_site={hex(s):next((r for r in records if r['observed_pc']-1==s),None) for s in sites})
                            if args.filter_input:
                                routes={}
                                for record in records:
                                    regs=dict(zip(REGS,record['registers24']));site=record['observed_pc']-1
                                    context=record['words'][195:201]
                                    key=f"{site:x}:{regs['SSH']:x}:history{regs['R4']:x}:program{context[0]:x}:graphX{context[2]:x}:graphY{context[5]:x}"
                                    start=regs['R6']-0xc00
                                    samples=2*record['words'][192]
                                    values=record['words'][64+start:64+min(start+samples,64)] if site==0xaa0 and 0<=start<64 else [regs['Y1']] if site==0xade else []
                                    node=routes.setdefault(key,dict(values=[],calls=0,partial_prefix_calls=0,unsupported_buffer_calls=0))
                                    node['calls']+=1;node['partial_prefix_calls']+=site==0xaa0 and len(values)<samples
                                    node['unsupported_buffer_calls']+=not bool(values)
                                    node['values'].extend(x-0x1000000 if x&0x800000 else x for x in values)
                                row['cpus'][cpu]['kernel_inputs']={k:dict(**{field:count for field,count in node.items() if field!='values'},
                                    count=len(node['values']),minimum=min(node['values']) if node['values'] else None,
                                    maximum=max(node['values']) if node['values'] else None,
                                    mean_square_word=sum(x*x for x in node['values'])/len(node['values']) if node['values'] else None,
                                    first_eight=node['values'][:8]) for k,node in routes.items()}
                        assert len(re.findall(r'CURRENT_CLEANUP cpu=\d+ site=[0-9a-f]+ word=200',log))==2*len(sites)
                        native=ROOT/'build/render-sequence'
                        assert sha256(native)==json.loads((OUT/'baseline-renderer.json').read_text())['binary_sha256']
                        resources=config['resources']
                        assert all(sha256(Path(p))==config['resource_sha256'][k] for k,p in resources.items())
                        flags=[resources[k] for k in ('ti2-arpeggiator.patterns','ti-wavetables.vwt','classic-waveforms.vcw')]+['0']
                        for option,key in [('effects','ti2-effect-presets.tables'),('envelopes','ti2-envelope.tables'),('filters','ti2-filter.tables'),('waves','ti2-waves.t2w'),('oscillators','ti2-oscillators.tables')]:flags+=['--ti2-'+option,resources[key]]
                        with (work/'native.log').open('w') as stream:
                            run_case([native,work/'native.wav',patch_file,events,'48000',str(frames),'256',*flags,'--ti2-classic-keyfollow','1','--tempo','120'],stdout=stream,stderr=subprocess.STDOUT,timeout=180,check=True)
                        _,original_audio=read_wav(work/'sealed.wav');_,native_audio=read_wav(work/'native.wav')
                        assert len(original_audio)==len(native_audio)==frames
                        row['baseline_native_sha256']=sha256(native)
                        row['baseline_native_audio_sha256']=sha256(work/'native.wav')
                        row['held_comparison']=compare(original_audio[held[0]:held[1]],native_audio[held[0]:held[1]],48000,0)
                        row['original_full_stats']=stats(original_audio);row['native_full_stats']=stats(native_audio)
                        row.update(valid=True,hook_debug_receipts=2*len(sites))
                    except (AssertionError,ValueError,RuntimeError,OSError,subprocess.SubprocessError) as error:
                        row.update(valid=False,error=str(error),logs={p.name:p.read_text() for p in work.glob('*.log')})
                row['scratch_removed']=not work.exists();report['rows'].append(row);write_json(result,report)
                print(color,row['valid'],row.get('error',''),flush=True)
                if not row['valid']:raise RuntimeError('live-join gate failed')
            report['completed']=True
        except (AssertionError,ValueError,RuntimeError,OSError,subprocess.SubprocessError) as error:
            report.update(completed=False,error=str(error),build_logs={p.name:p.read_text() for p in build.glob('*.log')})
    report['build_scratch_removed']=not build.exists();write_json(result,report)
    if not report['completed']:raise SystemExit(1)


if __name__ == '__main__':
    main()
