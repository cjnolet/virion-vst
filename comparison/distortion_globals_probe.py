#!/usr/bin/env python3
"""Qualify TI2-specific read-only control snapshots; no processor mutation."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
from types import SimpleNamespace

import numpy as np
from dsp_lab.provenance import sha256,toolchain,write_json
from dsp_lab.waveform import read_wav
from dsp_lab.workspace import audio_workspace,run_case
from calibrate_reference import calibrate
from reference_diagnostics import check_reference_log
import preset_control_semantics as controls


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--curve-neighborhoods',action='store_true',help='Read primary/wave neighborhoods across matched golden ordinary1/4/6 controls')
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--patch-volume',type=int,choices=range(128),default=None,help='Explicit original Patch Volume for the part output-coefficient observation')
    parser.add_argument('--calibration-only',action='store_true',help='Capture only golden-qualified calibration globals')
    parser.add_argument('--modern',action='store_true',help='Read newer reducer/fold graphs instead of spice overdrives')
    args=parser.parse_args()
    root=Path(__file__).resolve().parents[1];out=args.output.resolve()
    out.mkdir(parents=True,exist_ok=False)
    original=Path('/Users/cnolet/Documents/New project 2/virion-mpc')
    firmware=original/'private/ostirus/Access Virus TI.bin'
    golden=original/'private/edm-source-parity-20261220/reference'
    header=original/'private/gearmulator/source/axel/virusLib/device.h'
    prior=json.loads((root.parent/'virion-poly-glide-banks/private/preset-control-semantics/reference-readback-cli.json').read_text())
    report=dict(question=__doc__,source_sha256=sha256(root/'comparison/reference/render.cpp'),
        observer_sha256=sha256(root/'comparison/reference/distortion_globals.hpp'),
        recipe_sha256=sha256(Path(__file__)),firmware_sha256=sha256(firmware),
        tools=toolchain(),rows=[],status='starting',
        gates='Fresh pitch calibration, exact untouched/default/observed PCM, two MMUs, zero faults, initial/final512 readback. No interpretation before audio-neutrality passes.',
        snapshot_schedule='Read-only DSP callback queued 40960 rendered frames after the initial49152 readback, during the first held note; not an exact-instruction tap.')
    scratch=None
    try:
        with audio_workspace() as scratch:
            overlay=scratch/'overlay/virusLib';overlay.mkdir(parents=True)
            text=header.read_text();assert text.count('\tpublic:\n')==1
            text=text.replace('\tpublic:\n','\tpublic:\n        DspSingle* virionDiagnosticDsp(unsigned index) const noexcept { return index==0 ? m_dsp.get() : index==1 ? m_dsp2 : nullptr; }\n',1)
            text=re.sub(r'#include "([^/"\n]+\.h)"',r'#include "virusLib/\1"',text)
            (overlay/'device.h').write_text(text)
            compile_args=prior['compile_argv'][:]
            compile_args[1:1]=['-DVIRION_DISTORTION_GLOBALS=1','-I'+str(scratch/'overlay')]
            compile_args[compile_args.index('-o')+1]=str(scratch/'reference.o')
            compile_args[compile_args.index('-c')+1]=str(root/'comparison/reference/render.cpp')
            link=[str(scratch/'reference.o') if str(a).endswith('/reference.o') else str(a) for a in prior['link_argv']]
            link[link.index('-o')+1]=str(scratch/'reference')
            compiled=run_case(compile_args,capture_output=True,text=True,timeout=120,check=False)
            report['compile_argv']=compile_args;report['compile_exit']=compiled.returncode
            report['compile_output']=compiled.stdout+compiled.stderr
            if compiled.returncode:raise RuntimeError(compiled.stderr)
            result=subprocess.run(link,cwd=original/'build/reference',capture_output=True,text=True,timeout=120)
            if result.returncode:raise RuntimeError(result.stderr)
            helper=scratch/'reference'
            report.update(compile_argv=compile_args,link_argv=link,binary_sha256=sha256(helper),
                original_header_sha256=sha256(header),overlay_header_sha256=sha256(overlay/'device.h'))
            unobserved=helper
            if args.curve_neighborhoods:
                default_compile=[v for v in compile_args if v!='-DVIRION_DISTORTION_GLOBALS=1']
                default_compile[default_compile.index('-o')+1]=str(scratch/'reference-default.o')
                default_link=[str(scratch/'reference-default.o') if v==str(scratch/'reference.o') else v for v in link]
                unobserved=scratch/'reference-default';default_link[default_link.index('-o')+1]=str(unobserved)
                for command in (default_compile,default_link):
                    r=subprocess.run(command,cwd=original/'build/reference',capture_output=True,text=True,timeout=120,check=False)
                    report.setdefault('unobserved_build',[]).append(dict(command=command,exit=r.returncode,stdout=r.stdout,stderr=r.stderr))
                    r.check_returncode()
                report['unobserved_binary_sha256']=sha256(unobserved)
            cal=calibrate(helper,firmware,scratch/'calibration',require_mmu=True)
            write_json(out/'calibration.json',cal)
            common=['render',str(firmware),str(scratch/'calibration/sine.syx'),
                    str(scratch/'calibration/events-48000.tsv'),'48000','144000','256']
            def execute(command,log,env):
                with log.open('w') as stream:
                    run_case(list(map(str,command)),stdout=stream,stderr=stream,env=env,timeout=120)
                return check_reference_log(log,require_mmu=True)
            report['golden_diagnostics']=execute([golden,*common,scratch/'golden.wav'],scratch/'golden.log',os.environ.copy())
            _,expected=read_wav(scratch/'golden.wav')
            _,fresh=read_wav(scratch/'calibration/sine-48000.wav')
            assert np.array_equal(expected,fresh)
            if args.curve_neighborhoods:
                report['unobserved_diagnostics']=execute([unobserved,*common,scratch/'default.wav'],scratch/'default.log',os.environ.copy())
                _,default_audio=read_wav(scratch/'default.wav');assert np.array_equal(expected,default_audio)
                report['unobserved_golden_pcm_exact']=True
            env=os.environ.copy();env['VIRION_DISTORTION_GLOBALS_FILE']=str(scratch/'globals.tsv')
            env['VIRION_DISTORTION_DUMP_CODE']='1'
            if args.curve_neighborhoods:env['VIRION_DISTORTION_CURVE_NEIGHBORHOODS']='1'
            report['observer_diagnostics']=execute([helper,*common,scratch/'observed.wav',scratch/'initial.syx',scratch/'final.syx'],scratch/'observed.log',env)
            _,observed=read_wav(scratch/'observed.wav');assert np.array_equal(expected,observed)
            assert 50<=len((scratch/'globals.tsv').read_text().splitlines())<=30000
            report['default_and_observed_golden_pcm_exact']=True
            captured=(scratch/'globals.tsv').read_text().splitlines()
            code=[line for line in captured if line.split()[1]=='P']
            assert len(code)==5120
            (out/'original-dsp-code.tsv').write_text('\n'.join(code)+'\n')
            report['private_original_code_sha256']=sha256(out/'original-dsp-code.tsv')
            report['calibration_globals']=[line for line in captured if line.split()[1]!='P']
            os.environ['VIRION_DISTORTION_GLOBALS_FILE']=str(scratch/'globals.tsv')
            if args.curve_neighborhoods:os.environ['VIRION_DISTORTION_CURVE_NEIGHBORHOODS']='1'
            capture_args=SimpleNamespace(reference=helper,firmware=firmware,output=out,mode='distortion-modern-static' if args.modern else 'distortion-spice-static')
            cases=[] if args.calibration_only else controls.conditions(capture_args.mode)
            if args.curve_neighborhoods and not args.calibration_only:
                base=controls.conditions('distortion-modern-static')[0][1]
                cases=[(f'curve-k{kind}-d{drive}-w{wave}',base|{228:kind,229:drive,17:wave},100)
                       for kind in (1,4,6) for drive in (0,64,127) for wave in (0,127)]
                capture_args.require_final_readback=True
                (out/'golden').mkdir()
            for identity,edits,velocity in cases:
                if args.patch_volume is not None:edits=edits|{91:args.patch_volume};identity+=f'-v{args.patch_volume}'
                (scratch/'globals.tsv').unlink(missing_ok=True)
                baseline=None
                if args.curve_neighborhoods:
                    os.environ.pop('VIRION_DISTORTION_GLOBALS_FILE',None)
                    baseline_args=SimpleNamespace(**vars(capture_args))
                    baseline_args.reference=unobserved;baseline_args.output=out/'golden'
                    baseline,_=controls.capture(baseline_args,identity,edits,velocity)
                    write_json(out/'golden'/(identity+'.json'),baseline)
                    os.environ['VIRION_DISTORTION_GLOBALS_FILE']=str(scratch/'globals.tsv')
                receipt,_=controls.capture(capture_args,identity,edits,velocity)
                if baseline is not None:
                    assert baseline['audio_sha256']==receipt['audio_sha256'],'Curve observer changed golden PCM'
                    receipt['golden_pcm_exact']=True
                    receipt['golden_audio_sha256']=baseline['audio_sha256']
                values=(scratch/'globals.tsv').read_text().splitlines();assert 50<=len(values)<=(30000 if args.curve_neighborhoods else 13300)
                receipt['read_only_globals']=values;write_json(out/(identity+'.json'),receipt)
                report['rows'].append(dict(id=identity,status=receipt['status'],globals=values))
                print(identity,receipt['steady']['rms_dbfs'],values[:3],flush=True)
            report['status']='complete'
    except BaseException as error:
        report.update(status='failed',error=repr(error));raise
    finally:
        os.environ.pop('VIRION_DISTORTION_GLOBALS_FILE',None)
        os.environ.pop('VIRION_DISTORTION_CURVE_NEIGHBORHOODS',None)
        generated=out/'original-dsp-code.tsv'
        if generated.exists():
            report['removed_original_code_sha256']=sha256(generated);generated.unlink()
        report['generated_original_code_removed']=not generated.exists()
        report['scratch_removed']=scratch is not None and not scratch.exists()
        write_json(out/'protocol.json',report)


if __name__=='__main__':main()
