#!/usr/bin/env python3
"""TI2-specific stock-JIT cadence observations with untouched-audio gates.

DSP Lab owns capture, temporary files and execution. This script supplies TI2
NOP sites, state coordinates and repeated-edit controls. Callback observations
are delayed-PC records, never claimed instruction-retirement/sample timestamps.
"""
import argparse
from collections import Counter
import json
import os
from pathlib import Path
import subprocess

import numpy as np
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace, run_case
from bank import decode_single
from calibrate_reference import calibrate, sine_patch
from osc_filter_ablation import encode, current_single
from preset_control_semantics import BASE
from reference_diagnostics import check_reference_log
from dsp_lab.waveform import read_wav

SPEC=r'''
#include <dsp_lab/dsp56300_capture.hpp>
#include <atomic>
std::atomic<unsigned long long> cadenceHostFrame{0};
class CadenceTap final : public dsp_lab::Dsp56300Capture {
public:
 static uint64_t host(const void*) noexcept{return cadenceHostFrame.load();}
 static dsp_lab::Dsp56300CaptureSpec spec(){
  // One site only: observed_pc is delayed and cannot disambiguate a multi-site
  // trace. A record's requested single site identifies this graph boundary.
  dsp_lab::Dsp56300CaptureSpec s;s.pc=0x56311;
  s.capacity=16384;s.capture_execution_counters=true;s.request_precision=false;
  s.registers24={dsp56k::Reg_R1,dsp56k::Reg_R4,dsp56k::Reg_R5,dsp56k::Reg_R6,dsp56k::Reg_N6,dsp56k::Reg_M6};
  s.memory={{dsp56k::MemArea_Y,0x4856b,7},{dsp56k::MemArea_X,0x55248,1},
    {dsp56k::MemArea_X,0xb54,4},{dsp56k::MemArea_X,0x46eaf,1},
    {dsp56k::MemArea_Y,0x16,1},{dsp56k::MemArea_Y,0x28,2},
    {dsp56k::MemArea_Y,0x481a4,1},{dsp56k::MemArea_Y,0x48295,1}};
  s.context_samplers={{nullptr,host}};return s;
 }
 CadenceTap(dsp56k::DSP& d,dsp56k::Memory& m,unsigned i,const std::string& p)
 :Dsp56300Capture(d,m,spec()),cpu(i),file(p+"-dsp"+std::to_string(i)+".jsonl"){}
 unsigned cpu;std::ofstream file;
 void finish(){writeJsonl(file);file.flush();std::cerr<<"CADENCE_TAP cpu="<<cpu<<" hits="<<hits()<<" records="<<captured()<<"\n";}
};
'''
METHODS=r'''
    void installCadenceTap(){
      const char* prefix=std::getenv("VIRION_CADENCE_PREFIX");if(!prefix)return;
      for(unsigned i=0;i<2;++i){auto* w=device_->virionDiagnosticDsp(i);if(!w)throw std::runtime_error("two DSPs required");
        auto* t=new CadenceTap(w->getDSP(),w->getMemory(),i,prefix);cadenceTaps_.push_back(t);
        w->runOnDspThread([t]{t->install();t->arm();});}
    }
    ~Reference(){device_.reset();for(auto* t:cadenceTaps_){t->finish();if(t->isAttached())t->onDetach();delete t;}}
'''


def observed_source(source):
    assert '    size_t rate_,block_;' in source
    source=source.replace('namespace {', SPEC+'\nnamespace {',1)
    source=source.replace('    void saveProgram(',METHODS+'\n    void saveProgram(',1)
    source=source.replace('    size_t rate_,block_;','    std::vector<CadenceTap*> cadenceTaps_;\n    size_t rate_,block_;',1)
    needle='                if(argc>=10 && position==49152)'
    assert needle in source
    return source.replace(needle,'                cadenceHostFrame=position;\n                if(position==65024)reference.installCadenceTap();\n'+needle,1)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for flag in ('recipe','libraries','capture-include','overlay','firmware','output'):
        parser.add_argument('--'+flag,type=Path,required=True)
    args=parser.parse_args()
    for name in ('recipe','libraries','capture_include','overlay','firmware','output'):
        setattr(args,name,getattr(args,name).resolve())
    out=args.output;out.mkdir(parents=True,exist_ok=False)
    root=Path(__file__).resolve().parents[1];source=root/'comparison/reference/render.cpp'
    recipe=json.loads(args.recipe.read_text())
    receipt=dict(question='Original global/subspan smooth service ownership under repeated Cutoff edits',
        method='Single-site56311 stock-JIT DSP Lab delayed-PC observations; whole WAV must equal untouched original',
        source_sha256=sha256(source),probe_sha256=sha256(Path(__file__)),firmware_sha256=sha256(args.firmware),
        observer_header_sha256=sha256(args.capture_include/'dsp_lab/dsp56300_capture.hpp'),
        overlay_sha256=sha256(args.overlay/'virusLib/device.h'),rows=[])
    with audio_workspace() as scratch:
        def build(name,text,extra):
            cpp=scratch/(name+'.cpp');cpp.write_text(text);obj=scratch/(name+'.o');binary=scratch/name
            compile=recipe['compile'][:];compile[1:1]=extra
            compile[compile.index('-o')+1]=str(obj);compile[compile.index('-c')+1]=str(cpp)
            link=recipe['link'][:];link[link.index('-o')+1]=str(binary)
            link=[str(obj) if x.endswith('/reference.o') else str(args.libraries/x) if x.endswith('.a') else x for x in link]
            with (out/(name+'-build.log')).open('w') as log:
                for cmd in (compile,link):run_case(cmd,stdout=log,stderr=log,check=True,timeout=120)
            return binary
        try:
            golden=build('golden',source.read_text(),[])
            calibration=calibrate(golden,args.firmware,scratch/'calibration',require_mmu=True)
            write_json(out/'calibration.json',calibration)
            observed=build('observed',observed_source(source.read_text()),['-I'+str(args.overlay),'-I'+str(args.capture_include)])
            for mode in (1,5):
                _,data=decode_single(sine_patch());raw=bytearray(data);controls=BASE|{153:mode,17:64,40:127}
                for key,value in controls.items():raw[key]=value
                raw[240:250]=b'Cadence007';loaded=bytearray(raw);loaded[153]=0
                patch=scratch/'patch.syx';patch.write_bytes(encode(loaded,sine_patch()))
                keys=sorted(controls);events=[f'{n*256} parameter {key} {loaded[key]}' for n,key in enumerate(keys) if key not in (0,129)]
                assert max(int(x.split()[0]) for x in events)<47104
                events+= [f'47104 parameter 153 {mode}','65536 note_on 65 100',
                    '98304 ti_cc 40 96','98368 ti_cc 40 32','98432 ti_cc 40 100',
                    '108544 ti_cc 40 64','147456 note_off 65 0']
                tape=scratch/'events.tsv';tape.write_text('\n'.join(events)+'\n')
                final=bytearray(raw);final[40]=64;arms={}
                for variant,binary in [('golden',golden),('repeat',golden),('observed',observed)]:
                    wav=scratch/(variant+'.wav');initial=scratch/(variant+'-initial.syx');last=scratch/(variant+'-final.syx')
                    log=out/f'mode{mode}-{variant}.log';env=dict(os.environ)
                    if variant=='observed':env['VIRION_CADENCE_PREFIX']=str(scratch/'trace')
                    with log.open('w') as f:run_case([binary,'render',args.firmware.resolve(),patch,tape,48000,163840,256,wav,initial,last],env=env,stdout=f,stderr=f,timeout=120,check=True)
                    diagnostics=check_reference_log(log,require_mmu=True)
                    _,before=decode_single(current_single(initial.read_bytes(),'Cadence007'))
                    _,after=decode_single(current_single(last.read_bytes(),'Cadence007'))
                    assert before==raw and after==final
                    rate,audio=read_wav(wav);assert rate==48000 and audio.shape==(163840,2) and np.isfinite(audio).all()
                    arms[variant]=dict(audio_sha256=sha256(wav),initial_sha256=sha256(initial),final_sha256=sha256(last),diagnostics=diagnostics)
                row=dict(mode=mode,arms=arms,full_audio_exact=len({v['audio_sha256'] for v in arms.values()})==1,traces=[])
                assert row['full_audio_exact'],'Observer changed original audio'
                for cpu in (0,1):
                    trace=scratch/f'trace-dsp{cpu}.jsonl';records=[json.loads(line) for line in trace.read_text().splitlines()]
                    summary=dict(cpu=cpu,records=len(records),sha256=sha256(trace),pc_counts=dict(Counter(hex(r['observed_pc']) for r in records)))
                    selected=[r for r in records if r.get('site_pc')==0x56311]
                    summary['global_count']=len(selected)
                    summary['raw_X55248_deltas']=dict(Counter(str(b['words'][7]-a['words'][7]) for a,b in zip(selected,selected[1:])))
                    summary['graph_pairs']=dict(Counter(str((r['words'][13],r['words'][14],r['words'][15])) for r in selected))
                    summary['prior_graph_control_shifts']=dict(Counter(str(r['words'][0]) for r in selected))
                    by_host=Counter(r['context_values'][0] for r in selected)
                    summary['host_callback_record_counts']=dict(Counter(str(n) for n in by_host.values()))
                    summary['host_context_range']=[min(by_host),max(by_host)] if by_host else []
                    summary['selected_first_records']=records[:3]
                    row['traces'].append(summary)
                receipt['rows'].append(row);write_json(out/'receipt.json',receipt)
                assert sum(x['global_count'] for x in row['traces'])>0,'No single-site original graph observations'
        except Exception as error:
            receipt['status']='failed';receipt['error']=str(error);write_json(out/'receipt.json',receipt);raise
    receipt.update(status='complete',scratch_removed=not scratch.exists(),audio_retained=False)
    write_json(out/'receipt.json',receipt)


if __name__=='__main__':main()
