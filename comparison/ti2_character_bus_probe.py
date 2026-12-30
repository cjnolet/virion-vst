#!/usr/bin/env python3
"""Original pre-highpass ring bus; callbacks are not retirement clocks.

Requires exact complete audio and both 512-byte readbacks versus untouched and
repeat renders. Captures stay private; only counts and hashes survive cleanup.
"""
import argparse
import hashlib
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
    for name in ('recipe','libraries','capture-include','overlay','firmware','output'):
        parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--rate',type=int,choices=(44100,48000),required=True)
    args=parser.parse_args()
    for name in ('recipe','libraries','capture_include','overlay','firmware','output'):
        setattr(args,name,getattr(args,name).resolve())
    out=args.output;out.mkdir(parents=True,exist_ok=False)
    root=Path(__file__).resolve().parents[1]
    source=root/'comparison/reference/render.cpp'
    recipe=json.loads(args.recipe.read_text())
    # P5CC10 is the original ring-to-insert copy node NOP. Relocation is
    # resolved through its live descriptor. The generated node is entered by
    # an indirect jump. Limit its whole local range to single instructions,
    # then require the next-NOP PC and unadvanced destination registers.
    capture.SPEC=capture.SPEC.replace('spec(){','spec(dsp56k::Memory& memory){')
    capture.SPEC=capture.SPEC.replace('s.pc=0x56311',
        's.pc=memory.get(dsp56k::MemArea_X,0x5cc08)+(0x5cc10-0x5cc0e)')
    capture.SPEC=capture.SPEC.replace(' static uint64_t host',r''' template<unsigned Channel,unsigned Offset>
 static uint64_t ringWord(const void* context) noexcept {
  auto& m=*static_cast<const dsp56k::Memory*>(context);
  const auto start=m.get(dsp56k::MemArea_X,0x1f50+Channel)+m.get(dsp56k::MemArea_X,0x54139);
  return m.get(dsp56k::MemArea_Y,(start+Offset)&0xffffff);
 }
 template<unsigned Channel,std::size_t... I>
 static void ring(dsp_lab::Dsp56300CaptureSpec& s,dsp56k::Memory& m,std::index_sequence<I...>) {
  (s.context_samplers.push_back({&m,ringWord<Channel,I>}),...);
 }
 static uint64_t host''')
    capture.SPEC=capture.SPEC.replace('s.context_samplers={{nullptr,host}};return s;',
        's.context_samplers={{nullptr,host}};ring<0>(s,memory,std::make_index_sequence<64>{});ring<1>(s,memory,std::make_index_sequence<64>{});return s;')
    capture.SPEC=capture.SPEC.replace('s.request_precision=false;', 's.request_precision=true;s.precision_begin=s.pc-2;s.precision_end=s.pc+32;')
    capture.SPEC=capture.SPEC.replace('spec()),cpu','spec(m)),cpu').replace('s.capacity=16384','s.capacity=32768')
    capture.SPEC=capture.SPEC.replace(
        's.registers24={dsp56k::Reg_R1,dsp56k::Reg_R4,dsp56k::Reg_R5,dsp56k::Reg_R6,dsp56k::Reg_N6,dsp56k::Reg_M6}',
        's.registers24={dsp56k::Reg_R0,dsp56k::Reg_R2,dsp56k::Reg_R3,dsp56k::Reg_R4,dsp56k::Reg_R5,dsp56k::Reg_M6}')
    first=capture.SPEC.index('  s.memory=')
    last=capture.SPEC.index('  s.context_samplers=',first)
    capture.SPEC=capture.SPEC[:first]+'  s.memory={{dsp56k::MemArea_Y,0x20,8},\n      {dsp56k::MemArea_X,0x1f50,2},\n      {dsp56k::MemArea_X,0x54139,1},\n      {dsp56k::MemArea_X,0x1e80,128}};\n'+capture.SPEC[last:]
    receipt=dict(question='Actual pre-highpass ring-word copy into the Single insert bus',
        rate=args.rate,site='relocated P5CC10',scope='Pre-copy ring snapshots qualified by single-instruction local callback position; no native float scale or fitted gain',
        source_sha256=sha256(source),probe_sha256=sha256(Path(__file__)),
        firmware_sha256=sha256(args.firmware),
        observer_sha256=sha256(args.capture_include/'dsp_lab/dsp56300_capture.hpp'),rows=[])
    source_vectors={}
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
                raw[240:250]=b'CharBus014'
                patch=scratch/'patch.syx';patch.write_bytes(encode(raw,sine_patch()))
                events=[f'{n*256} parameter {key} {raw[key]}' for n,key in enumerate(sorted(controls)) if key not in (0,129)]
                events+=['65536 note_on 65 100','98304 note_off 65 0']
                tape=scratch/'events.tsv';tape.write_text('\n'.join(events)+'\n')
                row=dict(selector=selector,arms={})
                source_vectors[selector]=[]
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
                        _,actual=decode_single(current_single(state.read_bytes(),'CharBus014'))
                        assert actual==raw,'Original readback mismatch'
                    rate,audio=read_wav(wav)
                    assert rate==args.rate and audio.shape==(114688,2) and np.isfinite(audio).all() and np.any(audio)
                    row['arms'][variant]=dict(audio_sha256=sha256(wav),initial_sha256=sha256(initial),
                        final_sha256=sha256(final),diagnostics=diagnostics)
                row['full_audio_exact']=len({a['audio_sha256'] for a in row['arms'].values()})==1
                assert row['full_audio_exact'],'Observer changed original audio'
                row['traces']=[]
                for cpu in (0,1):
                    trace=scratch/f'trace-dsp{cpu}.jsonl'
                    records=[json.loads(line) for line in trace.read_text().splitlines()]
                    # Match the actual left/right ring-pointer descriptor; use
                    # only that channel's source. The other channel can be at
                    # a different producer/clear point and is not this tap.
                    selected=[r for r in records if r['registers24'][3] in (0x1f50,0x1f51)]
                    source_vectors[selector].extend(dict(channel=r['registers24'][3]-0x1f50,ring_offset=r['words'][10],host=r['context_values'][0],
                        words=r['context_values'][1+(r['registers24'][3]-0x1f50)*64:65+(r['registers24'][3]-0x1f50)*64]) for r in selected)
                    words=[w if w<0x800000 else w-0x1000000 for r in selected for w in r['context_values'][1+(r['registers24'][3]-0x1f50)*64:65+(r['registers24'][3]-0x1f50)*64]]
                    contexts=Counter(tuple(r['words'][:10]) for r in selected)
                    rail_contexts=[]
                    for record in selected:
                        channel=record['registers24'][3]-0x1f50
                        raw_words=record['context_values'][1+channel*64:65+channel*64]
                        rails=[i for i,w in enumerate(raw_words) if w in (0x800000,0x7fffff)]
                        if rails:rail_contexts.append(dict(host_context=record['context_values'][0],
                            channel=channel,ring_offset=record['words'][10],indices=rails))
                    row['traces'].append(dict(cpu=cpu,records=len(records),selected_records=len(selected),
                        trace_sha256=sha256(trace),
                        observed_pc_counts=dict(Counter(hex(r['observed_pc']) for r in selected)),
                        site_pc_counts=dict(Counter(hex(r['site_pc']) for r in selected)),
                        before_copy_position=all(r['observed_pc']==r['site_pc']+1 and r['registers24'][0] in (0x1e80,0x1ec0) and r['registers24'][5]==0xffffff for r in selected),
                        contexts=[dict(words=list(k),count=v) for k,v in contexts.items()],
                        register_contexts=[dict(registers=list(k),count=v) for k,v in Counter(tuple(r['registers24']) for r in selected).items()],
                        source_rail_contexts=rail_contexts,
                        bus_word_sha256=hashlib.sha256(np.asarray(words,dtype='<i4').tobytes()).hexdigest(),
                        bus_words=len(words),bus_abs_peak=max(map(abs,words),default=0),
                        bus_nonzero=sum(w!=0 for w in words),
                        bus_rail_words=sum(w in (-8388608,8388607) for w in words)))
                receipt['rows'].append(row);write_json(out/'receipt.json',receipt)
                print(args.rate,selector,'pass',flush=True)
        neutral=source_vectors[0];positive=source_vectors[6]
        assert len(neutral)==len(positive), 'Unmatched source vector counts'
        differences=[];word_mismatches=0;max_error=0
        for index,(before,after) in enumerate(zip(neutral,positive)):
            assert (before['channel'],before['ring_offset'],before['host'])==(after['channel'],after['ring_offset'],after['host']), 'Unmatched source owner/channel/ring/event context'
            changed=[i for i,(a,b) in enumerate(zip(before['words'],after['words'])) if a!=b]
            if changed:
                differences.append(dict(vector=index,channel=before['channel'],ring_offset=before['ring_offset'],host_context=before['host'],changed_words=len(changed)))
                word_mismatches+=len(changed)
                signed=lambda w:w if w<0x800000 else w-0x1000000
                max_error=max(max_error,max(abs(signed(before['words'][i])-signed(after['words'][i])) for i in changed))
        receipt['source_null']=dict(exact=not differences,matched_vectors=len(neutral),
            differing_vectors=len(differences),different_words=word_mismatches,max_word_error=max_error,
            first=differences[:1],last=differences[-1:],all_differing_vector_contexts=differences,
            scope='Complete original pre-HP source; no exclusion, gain, time or phase fitting')
        assert all(sum(t['selected_records'] for t in r['traces'])>0 for r in receipt['rows']), 'No qualified pre-highpass ring-copy contexts'
        assert all(t['before_copy_position'] for r in receipt['rows'] for t in r['traces']), 'Callback is not qualified before ring copy'
        receipt.update(status='pass',scratch_removed=not scratch.exists(),audio_retained=False)
    except Exception as error:
        receipt.update(status='failed',error=repr(error));raise
    finally:write_json(out/'receipt.json',receipt)


if __name__=='__main__':main()
