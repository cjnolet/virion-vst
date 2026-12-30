#!/usr/bin/env python3
"""Observe admitted original Single POSTMIX controls with exact-audio gates."""
import argparse
from collections import Counter
import json
import os
from pathlib import Path
import numpy as np
from dsp_lab.provenance import sha256,write_json
from dsp_lab.workspace import audio_workspace,run_case
from dsp_lab.waveform import read_wav
from bank import decode_single
from calibrate_reference import calibrate,sine_patch
from osc_filter_ablation import encode,current_single
from preset_control_semantics import BASE
from reference_diagnostics import check_reference_log
import control_smooth_cadence_probe as capture


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('recipe','libraries','capture-include','overlay','firmware','output'):
        parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--rate',type=int,choices=(44100,48000),default=48000)
    args=parser.parse_args()
    for name in ('recipe','libraries','capture_include','overlay','firmware','output'):
        setattr(args,name,getattr(args,name).resolve())
    out=args.output.resolve();out.mkdir(parents=True,exist_ok=False)
    root=Path(__file__).resolve().parents[1];source=root/'comparison/reference/render.cpp'
    recipe=json.loads(args.recipe.read_text())
    capture.SPEC=capture.SPEC.replace('spec(){','spec(dsp56k::Memory& memory){')
    capture.SPEC=capture.SPEC.replace('s.pc=0x56311','s.pc=0x50520')
    capture.SPEC=capture.SPEC.replace('s.request_precision=false','s.request_precision=true;s.precision_begin=0x50503;s.precision_end=0x50565')
    capture.SPEC=capture.SPEC.replace(' static uint64_t host',r''' template<unsigned Bank,unsigned Offset>
 static uint64_t part(const void* context) noexcept {
  auto& m=*static_cast<const dsp56k::Memory*>(context);
  const auto address=m.get(Bank?dsp56k::MemArea_Y:dsp56k::MemArea_X,0);
  return m.get(Bank?dsp56k::MemArea_Y:dsp56k::MemArea_X,address+Offset);
 }
 static uint64_t host''')
    a=capture.SPEC.index('  s.memory=');b=capture.SPEC.index('  s.context_samplers=',a)
    capture.SPEC=capture.SPEC[:a]+'''  s.memory={{dsp56k::MemArea_X,0x0,1},{dsp56k::MemArea_Y,0x0,1},
   {dsp56k::MemArea_X,0x46d2b,1},{dsp56k::MemArea_X,0x48101,1},
   {dsp56k::MemArea_Y,0x481a6,1},{dsp56k::MemArea_X,0x520b7,2},
   {dsp56k::MemArea_X,0x1f04,1},{dsp56k::MemArea_Y,0x16,1},
   {dsp56k::MemArea_Y,0x55247,1},{dsp56k::MemArea_Y,0x27,1},
   {dsp56k::MemArea_X,0x51ec4,10}};
'''+capture.SPEC[b:]
    capture.SPEC=capture.SPEC.replace('s.context_samplers={{nullptr,host}};',r'''s.context_samplers={{nullptr,host},
      {&memory,part<0,0x28>},{&memory,part<0,0x29>},{&memory,part<0,0x2a>},
      {&memory,part<0,0x2e>},{&memory,part<0,0x30>},{&memory,part<0,0x31>},
      {&memory,part<1,0x28>},{&memory,part<1,0x29>},{&memory,part<1,0x2a>},
      {&memory,part<1,0x2e>},{&memory,part<1,0x2f>},{&memory,part<1,0x30>},{&memory,part<1,0x31>}};''')
    capture.SPEC=capture.SPEC.replace('spec()),cpu','spec(m)),cpu')
    receipt=dict(question='Original admitted Single postmix route, performance words, live master and histories',
        rate=args.rate,site='P50520 exact local instruction range',source_sha256=sha256(source),
        probe_sha256=sha256(Path(__file__)),firmware_sha256=sha256(args.firmware),
        recipe_sha256=sha256(args.recipe),observer_sha256=sha256(args.capture_include/'dsp_lab/dsp56300_capture.hpp'),
        overlay_sha256=sha256(args.overlay/'virusLib/device.h'),
        libraries={str(p):sha256(p) for p in [args.libraries/x for x in ('virus/libvirusLib.a','synth/libsynthLib.a','resample/libresample.a','base/libbaseLib.a','dsp/dsp56kEmu/libdsp56kEmu.a','dsp/dsp56kBase/libdsp56kBase.a','dsp/asmjit/libasmjit.a')]},rows=[])
    try:
        with audio_workspace() as scratch:
            def build(name,text,extra):
                cpp=scratch/(name+'.cpp');cpp.write_text(text);obj=scratch/(name+'.o');binary=scratch/name
                compile=recipe['compile'][:];compile[1:1]=extra
                compile[compile.index('-o')+1]=str(obj);compile[compile.index('-c')+1]=str(cpp)
                link=recipe['link'][:];link[link.index('-o')+1]=str(binary)
                link=[str(obj) if x.endswith('/reference.o') else str(args.libraries/x) if x.endswith('.a') else x for x in link]
                for cmd in (compile,link):
                    p=run_case(cmd,capture_output=True,text=True,timeout=120)
                    if p.returncode:raise RuntimeError(p.stderr)
                receipt[name+'_sha256']=sha256(binary);return binary
            golden=build('golden',source.read_text(),[])
            receipt['calibration']=calibrate(golden,args.firmware,scratch/'calibration',require_mmu=True)
            observed=build('observed',capture.observed_source(source.read_text()),['-I'+str(args.overlay),'-I'+str(args.capture_include)])
            _,data=decode_single(sine_patch());raw=bytearray(data)
            controls=BASE|{17:64,282:0,225:0,226:64}
            for key,value in controls.items():raw[key]=value
            raw[240:250]=b'Postmix027'
            patch=scratch/'patch.syx';patch.write_bytes(encode(raw,sine_patch()))
            events=[f'{n*256} parameter {key} {raw[key]}' for n,key in enumerate(sorted(controls)) if key not in (0,129)]
            events+=['65536 note_on 65 100','73728 ti_cc 7 64','81920 ti_cc 11 64','90112 ti_cc 7 127','98304 ti_cc 11 127','106496 note_off 65 0']
            tape=scratch/'events.tsv';tape.write_text('\n'.join(events)+'\n')
            receipt['patch_sha256']=sha256(patch);receipt['events_sha256']=sha256(tape)
            for variant,binary in (('golden',golden),('repeat',golden),('observed',observed)):
                wav=scratch/(variant+'.wav');initial=scratch/(variant+'-initial.syx');final=scratch/(variant+'-final.syx')
                env=dict(os.environ)
                if variant=='observed':env['VIRION_CADENCE_PREFIX']=str(scratch/'trace')
                log=scratch/(variant+'.log')
                with log.open('w') as stream:
                    result=run_case([binary,'render',args.firmware,patch,tape,args.rate,122880,256,wav,initial,final],env=env,stdout=stream,stderr=stream,timeout=180)
                if result.returncode:
                    receipt['failure']=dict(arm=variant,returncode=result.returncode,log=log.read_text())
                    raise RuntimeError(receipt['failure'])
                diagnostics=check_reference_log(log,require_mmu=True)
                for state in (initial,final):
                    _,actual=decode_single(current_single(state.read_bytes(),'Postmix027'))
                    assert actual==raw,'Original live512 readback mismatch'
                rate,audio=read_wav(wav)
                assert rate==args.rate and audio.shape==(122880,2) and np.isfinite(audio).all() and np.any(audio)
                receipt['rows'].append(dict(arm=variant,audio_sha256=sha256(wav),initial_sha256=sha256(initial),final_sha256=sha256(final),diagnostics=diagnostics))
            assert len({r['audio_sha256'] for r in receipt['rows']})==1,'Observer changes original audio'
            receipt['traces']=[]
            for cpu in (0,1):
                records=[json.loads(x) for x in (scratch/f'trace-dsp{cpu}.jsonl').read_text().splitlines()]
                assert cpu!=0 or records,'Missing original Single POSTMIX observations'
                assert all(r['site_pc']==0x50520 and r['observed_pc']==0x50521 for r in records),'Unqualified POSTMIX observation position'
                receipt['traces'].append(dict(cpu=cpu,records=len(records),
                    pc_counts=dict(Counter(hex(r['observed_pc']) for r in records)),
                    words=[dict(words=list(k),count=n) for k,n in Counter(tuple(r['words']) for r in records).items()],
                    contexts=[dict(words=list(k),count=n) for k,n in Counter(tuple(r['context_values'][1:]) for r in records).items()]))
            receipt['workspace']=str(scratch)
        receipt['cleanup_verified']=not scratch.exists()
        receipt['status']='passed'
    finally:
        if 'scratch' in locals():receipt['cleanup_verified']=not scratch.exists()
        write_json(out/'receipt.json',receipt)
    print('PASS original Single postmix observer with identical golden/repeat/observed audio and all512 readbacks')


if __name__=='__main__':main()
