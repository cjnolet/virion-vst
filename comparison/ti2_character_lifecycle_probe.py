#!/usr/bin/env python3
"""TI2 Single Character selector lifecycle: single-site original observations.

DSP Lab owns capture, subprocesses and disposable storage. This adapter owns
the TI2 event sequence and original owner/graph coordinates. No audio survives.
"""
import argparse
from collections import Counter
import json
import os
from pathlib import Path
import sys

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


def graph_summary(record,selector):
    """Check freshly constructed original graph, including common bus nodes.

    Captured runtime descriptor entry words identify each actual kernel after
    relocation. Full private graph snapshots need not survive this check.
    """
    w=record['words'];base=record['addresses'][5]
    # P5518F is after the third (audio) graph constructor returns, before its
    # length field is committed. R3 is the authentic constructor's end cursor.
    root=w[77];length=base+512-root;words=w[103:615];entries=w[-4:]
    assert base<=root and root+length<=base+len(words),'Main graph outside capture'
    main=words[root-base:root-base+length]
    counts=[0,0,0,0];history_words=0
    for i,value in enumerate(main):
        if value not in entries:continue
        kind=entries.index(value);arity=3 if kind==3 else 2
        histories=(2,4,6,1)[kind]
        if i+1+arity+histories>len(main):continue
        args=main[i+1:i+1+arity]
        ports=args[-2:]
        if ports not in ([0x1e80,0x1e80],[0x1ec0,0x1ec0]):continue
        state=main[i+1+arity:i+1+arity+histories]
        assert state==([0x800000] if kind==3 else [0]*histories),'New original graph history was retained'
        counts[kind]+=1;history_words+=histories
    expected={0:[4,0,0,2],1:[2,2,2,2],2:[4,0,2,2],
              4:[2,0,6,2],5:[4,0,4,2],6:[2,0,6,4]}[selector]
    assert counts==expected,('Original graph topology mismatch',selector,counts,expected)
    return dict(selector=selector,main_graph_words=length,filter_gain_node_counts=counts,
                initialized_history_words=history_words,histories_exact=True,
                graph_root=root,host_context=record['context_values'][0])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('recipe','libraries','capture-include','overlay','firmware','output'):
        parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--rate',type=int,choices=(44100,48000),required=True)
    parser.add_argument('--site',type=lambda s:int(s,0),choices=(0x541f6,0x55155,0x5518f,0x5af77),required=True)
    parser.add_argument('--reload',action='store_true',help='Re-send the same complete Single program twice after selector edits')
    parser.add_argument('--retrigger',action='store_true',help='Add one held note after every edit to exercise new-owner activation')
    args=parser.parse_args()
    for name in ('recipe','libraries','capture_include','overlay','firmware','output'):
        setattr(args,name,getattr(args,name).resolve())
    out=args.output;out.mkdir(parents=True,exist_ok=False)
    source=Path(__file__).resolve().parent/'reference/render.cpp'
    recipe=json.loads(args.recipe.read_text())
    capture.SPEC=capture.SPEC.replace('s.pc=0x56311',f's.pc={args.site}')
    first=capture.SPEC.index('  s.memory=');last=capture.SPEC.index('  s.context_samplers=',first)
    capture.SPEC=capture.SPEC[:first]+'''  s.memory={{dsp56k::MemArea_X,0x5412e,27},
      {dsp56k::MemArea_X,0x1f38,63},{dsp56k::MemArea_X,0x550a3,6},
      {dsp56k::MemArea_X,0x566a6,3},
      {dsp56k::MemArea_X,0,4,true,dsp56k::Reg_R1},
      {dsp56k::MemArea_X,0xfffe00,512,true,dsp56k::Reg_R3},
      {dsp56k::MemArea_X,0x5951f,1},{dsp56k::MemArea_X,0x5969b,1},
      {dsp56k::MemArea_X,0x5971f,1},{dsp56k::MemArea_X,0x5af59,1}};
'''+capture.SPEC[last:]
    if args.site==0x5af77:
        capture.SPEC=capture.SPEC.replace('s.capacity=16384','s.capacity=32768')
        capture.SPEC=capture.SPEC.replace('spec(){','spec(dsp56k::Memory& memory){')
        capture.SPEC=capture.SPEC.replace(f's.pc={args.site}',
            's.pc=memory.get(dsp56k::MemArea_X,0x5af59)+(0x5af77-0x5af5f)')
        capture.SPEC=capture.SPEC.replace('spec()),cpu','spec(m)),cpu')
        first=capture.SPEC.index('  s.memory=');last=capture.SPEC.index('  s.context_samplers=',first)
        capture.SPEC=capture.SPEC[:first]+'''  s.memory={{dsp56k::MemArea_X,0x1f38,63},
          {dsp56k::MemArea_X,0x5412d,1},
          {dsp56k::MemArea_X,0,1,true,dsp56k::Reg_R1}};
'''+capture.SPEC[last:]
    # Successive edits are separated by 8192 frames. Every value, including
    # repeated same-selector writes, travels the original extended SysEx path.
    transitions=[(73728,6),(81920,6),(90112,1),(98304,1),
                 (106496,0),(114688,0),(122880,6),(131072,2),
                 (139264,4),(147456,5),(155648,6)]
    frames=229376 if args.reload else 180224
    receipt=dict(question='Does each original Character selector edit rebuild or reuse the Single graph?',
        rate=args.rate,site=args.site,transitions=transitions,retrigger=args.retrigger,program_reloads=[172032,196608] if args.reload else [],
        scope='Single-site delayed callback context; no instruction-retirement or sample-clock assertion',
        source_sha256=sha256(source),probe_sha256=sha256(Path(__file__)),
        firmware_sha256=sha256(args.firmware),recipe_sha256=sha256(args.recipe),
        observer_sha256=sha256(args.capture_include/'dsp_lab/dsp56300_capture.hpp'),
        overlay_sha256=sha256(args.overlay/'virusLib/device.h'),argv=sys.argv,arms={})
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
            original=source.read_text()
            if args.reload:
                original=original.replace('    void saveProgram(','''    void reloadSingle(){
        synthLib::SMidiEvent patch(synthLib::MidiEventSource::Host);
        patch.sysex.assign(sysex_.begin(),sysex_.end());events.push_back(patch);
    }
    void saveProgram(''',1)
                original=original.replace('                if(argc>=10 && position==49152)',
                    '                if(position==172032 || position==196608)reference.reloadSingle();\n                if(argc>=10 && position==49152)',1)
            golden=build('golden',original,[])
            write_json(out/'calibration.json',calibrate(golden,args.firmware,scratch/'calibration',require_mmu=True))
            observed=build('observed',capture.observed_source(original),
                ['-I'+str(args.overlay),'-I'+str(args.capture_include)])
            _,data=decode_single(sine_patch());raw=bytearray(data)
            controls=BASE|{17:64,282:6,225:0,226:64}
            for key,value in controls.items():raw[key]=value
            raw[240:250]=b'CharLife15'
            patch=scratch/'patch.syx';patch.write_bytes(encode(raw,sine_patch()))
            events=[f'{n*256} parameter {key} {raw[key]}' for n,key in enumerate(sorted(controls)) if key not in (0,129)]
            events+=['65536 note_on 65 100']+[f'{at} parameter 282 {value}' for at,value in transitions]
            events+=['163840 note_off 65 0']
            if args.retrigger:
                for n,(at,_) in enumerate(transitions):
                    events.extend([f'{at+1024} note_on {48+n} 100',f'163840 note_off {48+n} 0'])
                if args.reload:events+=['180224 note_on 72 100','204800 note_on 74 100','221184 note_off 72 0','221184 note_off 74 0']
                events.sort(key=lambda line:int(line.split()[0]))
            tape=scratch/'events.tsv';tape.write_text('\n'.join(events)+'\n')
            receipt['events_sha256']=sha256(tape)
            for variant,binary in (('golden',golden),('repeat',golden),('observed',observed)):
                wav=scratch/(variant+'.wav');initial=scratch/(variant+'-initial.syx');final=scratch/(variant+'-final.syx')
                env=dict(os.environ)
                if variant=='observed':env['VIRION_CADENCE_PREFIX']=str(scratch/'trace')
                log=out/(variant+'.log')
                with log.open('w') as stream:
                    run_case([binary,'render',args.firmware,patch,tape,args.rate,frames,256,wav,initial,final],
                        env=env,stdout=stream,stderr=stream,check=True,timeout=180)
                diagnostics=check_reference_log(log,require_mmu=True)
                for state in (initial,final):
                    _,actual=decode_single(current_single(state.read_bytes(),'CharLife15'))
                    assert actual==raw,'Original 512-byte readback mismatch'
                rate,audio=read_wav(wav)
                assert rate==args.rate and audio.shape==(frames,2) and np.isfinite(audio).all()
                assert np.any(audio!=0),'Silent positive control'
                receipt['arms'][variant]=dict(audio_sha256=sha256(wav),initial_sha256=sha256(initial),
                    final_sha256=sha256(final),diagnostics=diagnostics)
            receipt['full_audio_exact']=len({a['audio_sha256'] for a in receipt['arms'].values()})==1
            assert receipt['full_audio_exact'],'Observer changed original audio'
            receipt['traces']=[]
            for cpu in (0,1):
                trace=scratch/f'trace-dsp{cpu}.jsonl'
                records=[json.loads(line) for line in trace.read_text().splitlines()]
                summary=dict(cpu=cpu,records=len(records),trace_sha256=sha256(trace),
                    by_host=dict(Counter(str(r['context_values'][0]) for r in records)))
                if args.site==0x5518f:
                    expected=transitions+([(172032,6),(196608,6)] if args.reload else [])
                    assert len(records)==len(expected),'Unexpected number of original graph rebuilds'
                    summary['graphs']=[graph_summary(record,selector) for record,(_,selector) in zip(records,expected)]
                    roots=[graph['graph_root'] for graph in summary['graphs']]
                    summary['consecutive_graph_roots_differ']=all(a!=b for a,b in zip(roots,roots[1:]))
                    assert summary['consecutive_graph_roots_differ'],'Original graph was reused'
                if args.site==0x5af77:
                    common=[r for r in records if r['registers24'][0]==0x1f6e]
                    summary['common_gain_calls']=len(common)
                    summary['state_gain_counts']=[dict(state=k[0],gain=k[1],count=v)
                        for k,v in sorted(Counter((r['words'][3],r['words'][54]) for r in common).items())]
                    summary['fade_steps']=dict(Counter(str(r['words'][63]) for r in common))
                    summary['all_state_counts']=dict(Counter(str(r['words'][3]) for r in records))
                    summary['audio_graph_roots']=dict(Counter(str(r['words'][50]) for r in records))
                    by_host={}
                    for r in records:by_host.setdefault(r['context_values'][0],set()).add((r['words'][50],r['words'][3]))
                    overlaps={str(k):[list(x) for x in sorted(v)] for k,v in by_host.items() if len({x[0] for x in v})>1}
                    summary['multiple_graph_host_context_count']=len(overlaps)
                    summary['multiple_graph_host_context_examples']=dict(list(overlaps.items())[:16])
                receipt['traces'].append(summary)
            assert any(t['records'] for t in receipt['traces']),'No lifecycle calls observed'
        receipt.update(status='pass',scratch_removed=not scratch.exists(),audio_retained=False)
    except Exception as error:
        receipt.update(status='failed',error=repr(error));raise
    finally:write_json(out/'receipt.json',receipt)


if __name__=='__main__':main()
