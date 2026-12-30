#!/usr/bin/env python3
"""Original gain-node context; diagnostic callbacks are not retirement clocks.

Requires exact complete audio and both 512-byte readbacks versus untouched and
repeat renders. Captures stay private; only counts and hashes survive cleanup.
"""
import argparse
from collections import Counter
import json
import os
from pathlib import Path

import numpy as np
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace, run_case
from dsp_lab.waveform import read_wav
from bank import decode_single
from calibrate_reference import calibrate, sine_patch
from osc_filter_ablation import encode, current_single
from preset_control_semantics import BASE
from reference_diagnostics import check_reference_log
import control_smooth_cadence_probe as capture


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('recipe','libraries','capture-include','overlay','firmware','coefficients','output'):
        parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--rate',type=int,choices=(44100,48000),required=True)
    args=parser.parse_args()
    for name in ('recipe','libraries','capture_include','overlay','firmware','coefficients','output'):
        setattr(args,name,getattr(args,name).resolve())
    out=args.output;out.mkdir(parents=True,exist_ok=False)
    root=Path(__file__).resolve().parents[1]
    source=root/'comparison/reference/render.cpp'
    recipe=json.loads(args.recipe.read_text())
    bank=args.coefficients.read_bytes()
    assert len(bank)==272
    bass_target=int.from_bytes(bank[-3:],'little',signed=False)
    # P5AF77 is a real runtime NOP after the gain vector loop. R1 still
    # identifies its target. Y20..27 hold the caller's vector context.
    capture.SPEC=capture.SPEC.replace('spec(){','spec(dsp56k::Memory& memory){')
    capture.SPEC=capture.SPEC.replace('s.pc=0x56311',
        's.pc=memory.get(dsp56k::MemArea_X,0x5af59)+(0x5af77-0x5af5f)')
    capture.SPEC=capture.SPEC.replace('spec()),cpu','spec(m)),cpu').replace('s.capacity=16384','s.capacity=32768')
    first=capture.SPEC.index('  s.memory=')
    last=capture.SPEC.index('  s.context_samplers=',first)
    capture.SPEC=capture.SPEC[:first]+'''  s.memory={{dsp56k::MemArea_Y,0x20,8},
      {dsp56k::MemArea_X,0,1,true,dsp56k::Reg_R1},
      {dsp56k::MemArea_X,0,2,true,dsp56k::Reg_R3}};
'''+capture.SPEC[last:]
    receipt=dict(question='Actual gain-node vector and target context with Character Off versus Bass Enhancer',
        rate=args.rate,site='P5AF77',scope='Delayed callback context only; no sample-clock or FX float-scale assertion',
        source_sha256=sha256(source),probe_sha256=sha256(Path(__file__)),
        firmware_sha256=sha256(args.firmware),coefficients_sha256=sha256(args.coefficients),
        observer_sha256=sha256(args.capture_include/'dsp_lab/dsp56300_capture.hpp'),rows=[])
    try:
        with audio_workspace() as scratch:
            def build(name,text,extra):
                cpp=scratch/(name+'.cpp');cpp.write_text(text);obj=scratch/(name+'.o');binary=scratch/name
                compile=recipe['compile'][:];compile[1:1]=extra
                compile[compile.index('-o')+1]=str(obj);compile[compile.index('-c')+1]=str(cpp)
                link=recipe['link'][:];link[link.index('-o')+1]=str(binary)
                link=[str(obj) if x.endswith('/reference.o') else str(args.libraries/x) if x.endswith('.a') else x for x in link]
                with (out/(name+'-build.log')).open('w') as log:
                    for cmd in (compile,link):run_case(cmd,stdout=log,stderr=log,check=True,timeout=120)
                receipt[name+'_sha256']=sha256(binary)
                return binary
            golden=build('golden',source.read_text(),[])
            write_json(out/'calibration.json',calibrate(golden,args.firmware,scratch/'calibration',require_mmu=True))
            observed=build('observed',capture.observed_source(source.read_text()),
                ['-I'+str(args.overlay),'-I'+str(args.capture_include)])
            for selector in (0,6):
                _,data=decode_single(sine_patch());raw=bytearray(data)
                controls=BASE|{17:64,282:selector,225:0,226:64}
                for key,value in controls.items():raw[key]=value
                raw[240:250]=b'CharCtx011'
                patch=scratch/'patch.syx';patch.write_bytes(encode(raw,sine_patch()))
                events=[f'{n*256} parameter {key} {raw[key]}' for n,key in enumerate(sorted(controls)) if key not in (0,129)]
                events+=['65536 note_on 65 100','98304 note_off 65 0']
                tape=scratch/'events.tsv';tape.write_text('\n'.join(events)+'\n')
                row=dict(selector=selector,arms={})
                for variant,binary in (('golden',golden),('repeat',golden),('observed',observed)):
                    wav=scratch/(variant+'.wav');initial=scratch/(variant+'-initial.syx');final=scratch/(variant+'-final.syx')
                    env=dict(os.environ)
                    if variant=='observed':env['VIRION_CADENCE_PREFIX']=str(scratch/'trace')
                    log=out/f'selector{selector}-{variant}.log'
                    with log.open('w') as stream:
                        run_case([binary,'render',args.firmware,patch,tape,args.rate,114688,256,wav,initial,final],
                            env=env,stdout=stream,stderr=stream,check=True,timeout=120)
                    diagnostics=check_reference_log(log,require_mmu=True)
                    for state in (initial,final):
                        _,actual=decode_single(current_single(state.read_bytes(),'CharCtx011'))
                        assert actual==raw,'Original readback mismatch'
                    rate,audio=read_wav(wav)
                    assert rate==args.rate and audio.shape==(114688,2) and np.isfinite(audio).all()
                    row['arms'][variant]=dict(audio_sha256=sha256(wav),initial_sha256=sha256(initial),
                        final_sha256=sha256(final),diagnostics=diagnostics)
                row['full_audio_exact']=len({a['audio_sha256'] for a in row['arms'].values()})==1
                assert row['full_audio_exact'],'Observer changed original audio'
                row['traces']=[]
                for cpu in (0,1):
                    trace=scratch/f'trace-dsp{cpu}.jsonl'
                    records=[json.loads(line) for line in trace.read_text().splitlines()]
                    contexts=Counter(tuple(r['words'][:8]) for r in records)
                    targets=Counter(tuple(r['words'][8:9]) for r in records)
                    row['traces'].append(dict(cpu=cpu,records=len(records),trace_sha256=sha256(trace),
                        contexts=[dict(words=list(k),count=v) for k,v in contexts.items()],
                        distinct_target_words=len(targets),target_counts=sorted(targets.values()),
                        bass_target_records=targets[(bass_target,)]))
                receipt['rows'].append(row);write_json(out/'receipt.json',receipt)
                print(args.rate,selector,'pass',flush=True)
        assert any(t['records'] for r in receipt['rows'] if r['selector']==6 for t in r['traces']), 'No Character gain context observed'
        for row in receipt['rows']:
            assert sum(t['bass_target_records'] for t in row['traces'])==(1536 if row['selector']==6 else 0)
            assert all(context['words']==[6,13,64,8192,63,32,31,0]
                for trace in row['traces'] for context in trace['contexts'])
        receipt.update(status='pass',scratch_removed=not scratch.exists(),audio_retained=False)
    except Exception as error:
        receipt.update(status='failed',error=repr(error));raise
    finally:write_json(out/'receipt.json',receipt)


if __name__=='__main__':main()
