#!/usr/bin/env python3
"""TI2 Chili transfer check with original-Off input and Mint positive controls.

No fitted gain/delay. Existing insert bus calibration and Patch Volume table
are fixed; reference fidelity remains separate from native full-patch acceptance.
"""
import argparse,ctypes,io,json,subprocess,tarfile
from pathlib import Path
from types import SimpleNamespace
import numpy as np
from dsp_lab.workspace import audio_workspace,run_case
from dsp_lab.waveform import compare
from dsp_lab.provenance import sha256,write_json,toolchain
from calibrate_reference import calibrate
import preset_control_semantics as controls

def main():
 ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--output',type=Path,required=True);ap.add_argument('--rate-clock-objective',action='store_true',help='Supplementary Rate18 sample-hold interval/level objective; raw waveform failures remain retained');ap.add_argument('--preroll-frames',type=int,choices=(49152,65536,98304),default=65536,help='Explicit note onset; shifts the gate, comparison windows and total frames together without changing setter times');ap.add_argument('--candidate-header',type=Path,default=None,help='Explicit isolated TI distortion candidate; never modifies production headers');ap.add_argument('--pilot',action='store_true');ap.add_argument('--shapes',type=int,nargs='+',choices=(0,127));ap.add_argument('--volumes',type=int,nargs='+',choices=range(128));ap.add_argument('--highcuts',type=int,nargs='+',default=None);ap.add_argument('--qualities',type=int,nargs='+',default=None);ap.add_argument('--trebles',type=int,nargs='+',default=None);ap.add_argument('--tones',type=int,nargs='+',default=None);ap.add_argument('--selectors',type=int,nargs='+',default=None);ap.add_argument('--output-highpass',action='store_true',help='Supplementary declared de-embedding/order arm; preserve raw comparison separately');ap.add_argument('--word-output-highpass',action='store_true',help='Supplementary exact signed-word output filter, fixed existing bus calibration; does not replace the floating or raw arms');args=ap.parse_args()
 if args.output_highpass and args.word_output_highpass:raise ValueError('Choose a single explicit output-highpass model')
 shift=args.preroll_frames-controls.ENTRY
 controls.ENTRY+=shift;controls.RELEASE+=shift;controls.FRAMES+=shift
 controls.WINDOW=tuple(frame+shift for frame in controls.WINDOW)
 root=Path(__file__).resolve().parents[1];out=args.output.resolve();out.mkdir(parents=True,exist_ok=False)
 original=Path('/Users/cnolet/Documents/New project 2/virion-mpc');firmware=original/'private/ostirus/Access Virus TI.bin'
 prior=json.loads((root.parent/'virion-poly-glide-banks/private/preset-control-semantics/reference-readback-cli.json').read_text())
 plan=dict(question=__doc__,preroll_frames=controls.ENTRY,note_off=controls.RELEASE,frames=controls.FRAMES,steady_window=controls.WINDOW,tools=toolchain(),native_sha256=sha256(root/'include/virion/ti2_distortion.hpp'),native_adapter_sha256=sha256(root/'comparison/spice_prediction_probe.cpp'),control_recipe_sha256=sha256(Path(controls.__file__)),recipe_sha256=sha256(Path(__file__)),rows=[],status='starting',
  acceptance='Exploratory model: Mint positive control and Chili require steady unfitted SNR >=30dB and absolute level gap <=0.1dB; attack and tail reported separately. Full-patch, rates other than48k and hardware remain separate.',offset=0,fitting='none',output_highpass_deembedding=args.output_highpass or args.word_output_highpass,output_highpass_model="word" if args.word_output_highpass else "float" if args.output_highpass else "none")
 if args.rate_clock_objective:plan['rate_objective']='Supplementary only, sine source/Quality>=120/nonzero Drive: median detected hold-update interval differs by <=1frame and absolute steady RMS gap<=0.3dB. Fixed known-HP residual and1e-5 threshold, no fitted gain/offset. Raw waveform gate is retained independently; no whole-patch/hardware acceptance.'
 work=None
 try:
  with audio_workspace() as work:
   c=prior['compile_argv'][:];c[c.index('-o')+1]=str(work/'reference.o');c[c.index('-c')+1]=str(root/'comparison/reference/render.cpp');run_case(c,capture_output=True,text=True,timeout=120)
   link=[str(work/'reference.o') if str(a).endswith('/reference.o') else str(a) for a in prior['link_argv']];link[link.index('-o')+1]=str(work/'reference');subprocess.run(link,cwd=original/'build/reference',capture_output=True,text=True,check=True,timeout=120)
   cal=calibrate(work/'reference',firmware,work/'calibration',require_mmu=True);write_json(out/'calibration.json',cal)
   sdk=Path(subprocess.check_output(['xcrun','--show-sdk-path'],text=True).strip());lib=work/'prediction.dylib'
   headers=work/'headers';headers.mkdir();archive=subprocess.check_output(['git','archive','7fdcc3e4ae6e773a8223a68c13a86b2e2f5671ad:src/dsp_lab/include'],cwd=root.parent/'dsp-lab-thread-placement')
   with tarfile.open(fileobj=io.BytesIO(archive)) as tar:tar.extractall(headers,filter='data')
   overlay=[]
   if args.candidate_header:
    candidate=args.candidate_header.resolve();target=work/'candidate/virion/ti2_distortion.hpp';target.parent.mkdir(parents=True);target.write_bytes(candidate.read_bytes());overlay=['-I'+str(work/'candidate')];plan.update(candidate_header_sha256=sha256(candidate),candidate_header=str(candidate))
   argv=['c++','-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic','-dynamiclib','-fPIC','-isystem',str(sdk/'usr/include/c++/v1'),'-I'+str(headers),*overlay,'-I'+str(root/'include'),'-I'+str(root/'include/virion'),str(root/'comparison/spice_prediction_probe.cpp'),'-o',str(lib)]
   build=run_case(argv,capture_output=True,text=True,timeout=120);plan.update(compile_argv=argv,compile_exit=build.returncode,compile_output=build.stdout+build.stderr);assert build.returncode==0,build.stdout+build.stderr;plan.update(native_binary_sha256=sha256(lib),compile_argv=argv,reference_binary_sha256=sha256(work/'reference'))
   fn=ctypes.CDLL(str(lib)).virionSpicePrediction;ptr=ctypes.POINTER(ctypes.c_float);fn.argtypes=[ptr,ptr,ctypes.c_size_t,ctypes.c_uint,ctypes.c_uint,ctypes.c_uint,ctypes.c_uint,ctypes.c_uint,ctypes.c_uint,ctypes.c_uint,ctypes.c_uint];fn.restype=ctypes.c_int
   ca=SimpleNamespace(reference=work/'reference',firmware=firmware,output=out,mode='distortion-spice-transfer')
   cases=controls.conditions(ca.mode)
   if args.selectors:cases=[x for x in cases if x[1][228] in [0,20,*args.selectors]]
   else:cases=[x for x in cases if x[1][228] not in (15,17,18,19)]
   if args.pilot:cases=[x for x in cases if x[1][17]==0 and x[1][91]==100]
   if args.shapes:cases=[x for x in cases if x[1][17] in args.shapes]
   if args.volumes:cases=[x for x in cases if x[1][91] in args.volumes]
   if args.highcuts:cases=[(identity+f'-h{highcut}',edits|{327:highcut},velocity) for identity,edits,velocity in cases for highcut in args.highcuts]
   if args.qualities:cases=[(identity+f'-q{quality}',edits|{329:quality},velocity) for identity,edits,velocity in cases for quality in args.qualities]
   if args.tones:cases=[(identity+f'-t{tone}',edits|{330:tone},velocity) for identity,edits,velocity in cases for tone in args.tones]
   if args.trebles:cases=[(identity+f'-r{treble}',edits|{326:treble},velocity) for identity,edits,velocity in cases for treble in args.trebles]
   plan['conditions']=cases;write_json(out/'protocol.json',plan)
   for identity,edits,velocity in cases:
    receipt,audio=controls.capture(ca,identity,edits,velocity)
    if edits[228]==0:dry=np.ascontiguousarray(audio,dtype=np.float32)
    else:
     predicted=np.empty_like(dry);status=fn(dry.ctypes.data_as(ptr),predicted.ctypes.data_as(ptr),len(dry),edits[228],edits[229],edits[91],(2 if args.word_output_highpass else int(args.output_highpass)),edits[330],edits.get(326,0),edits[329],edits.get(327,0));assert status==0,'Requested model unavailable; apply the explicitly retained candidate patch only for its declared research task';assert np.isfinite(predicted).all()
     row=dict(id=identity,kind=edits[228],regions={})
     for name,(a,b) in dict(attack=(controls.ENTRY,controls.WINDOW[0]),steady=controls.WINDOW,tail=(controls.RELEASE,controls.FRAMES)).items():row['regions'][name]=compare(audio[a:b],predicted[a:b],controls.RATE)
     m=row['regions']['steady']
     if args.rate_clock_objective and edits[228]==18 and edits[17]==0 and edits[229]>0 and edits[329]>=120:
      def intervals(signal):
       a,b=controls.WINDOW;y=signal[:,0];delta=np.abs(y[1:]-4186206./4194304.*y[:-1]);hits=np.flatnonzero(delta[a:b]>1e-5);gaps=np.diff(hits)
       return dict(updates=int(len(hits)),median_frames=None if not len(gaps) else float(np.median(gaps)),minimum_frames=None if not len(gaps) else int(np.min(gaps)),maximum_frames=None if not len(gaps) else int(np.max(gaps)))
      clock=dict(reference=intervals(audio),candidate=intervals(predicted));row['rate_clock']=clock
      row['rate_clock_passed']=bool(clock['reference']['median_frames'] is not None and clock['candidate']['median_frames'] is not None and abs(clock['reference']['median_frames']-clock['candidate']['median_frames'])<=1 and abs(m['level_delta_db'])<=.3)
     row['passed']=bool(m['snr_db'] is not None and m['snr_db']>=30 and abs(m['level_delta_db'])<=.1);plan['rows'].append(row);print(identity,m['snr_db'],m['level_delta_db'],flush=True);write_json(out/'protocol.json',plan)
   plan['status']='complete';plan['all_passed']=all(r['passed'] for r in plan['rows'])
 except BaseException as e:plan.update(status='failed',error=repr(e));raise
 finally:
  plan['scratch_removed']=work is not None and not work.exists();write_json(out/'protocol.json',plan)
if __name__=='__main__':main()
