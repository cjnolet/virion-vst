#!/usr/bin/env python3
"""Capture read-only original FX global marker/pair/owner lifecycle contexts."""
import argparse,json,subprocess,sys
from pathlib import Path
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_effect_presets import require
def main():
 p=argparse.ArgumentParser(description=__doc__)
 for n in ('firmware','recipe','original-build','diagnostic-include','output'):p.add_argument('--'+n,type=Path,required=True)
 a=p.parse_args();root=Path(__file__).resolve().parents[1];require(not a.output.exists(),'Use a fresh private output directory');require(sha256(a.firmware)==FIRMWARE_SHA256,'Unexpected firmware')
 a.output.mkdir(parents=True);out=a.output.resolve();sys.path.insert(0,str(root/'comparison'))
 from reference_diagnostics import check_reference_log
 recipe=json.loads(a.recipe.read_text());report=dict(scope='Read-only two-DSP FX shared-marker/pair/owner snapshots across bounded Single events; callback snapshots are not retirement timestamps or proof of control readback/graph activation',runs=[],firmware_sha256=sha256(a.firmware),recipe_sha256=sha256(a.recipe),observer_sha256=sha256(root/'comparison/reference/fx_global_context.cpp'),driver_sha256=sha256(Path(__file__)),diagnostic_header_sha256=sha256(a.diagnostic_include/'virusLib/device.h'))
 try:
  with audio_workspace() as scratch:
   obj=scratch/'context.o';binary=scratch/'context';compile=recipe['compile'][:];compile[1:1]=['-I'+str(a.diagnostic_include.resolve())];compile[compile.index('-o')+1]=str(obj);compile[compile.index('-c')+1]=str(root/'comparison/reference/fx_global_context.cpp')
   link=[str(obj) if x.endswith('/reference.o') else x for x in recipe['link']];link[link.index('-o')+1]=str(binary)
   libraries=[Path(x) if Path(x).is_absolute() else a.original_build/Path(x) for x in link if x.endswith(('.a','.dylib'))];report['libraries_sha256']={str(q.resolve()):sha256(q) for q in libraries if q.is_file()};require(bool(report['libraries_sha256']),'Missing linked libraries')
   for name,command in [('build',compile),('link',link)]:
    r=subprocess.run(command,cwd=a.original_build,capture_output=True,text=True);report['runs'].append(dict(name=name,command=command,exit=r.returncode,stdout=r.stdout,stderr=r.stderr));require(r.returncode==0,name)
   report['binary_sha256']=sha256(binary)
   for rate in (44100,48000):
    r=subprocess.run([str(binary),str(a.firmware.resolve()),str(rate)],capture_output=True,text=True,timeout=180);log=out/f'context-{rate}.log';log.write_text(r.stdout+r.stderr)
    require(r.returncode==0,'Original capture failed; inspect private log');data=json.loads(next(line for line in r.stdout.splitlines() if line.startswith('{')));diagnostics=check_reference_log(log,require_mmu=True)
    require(diagnostics['mmu_mappings']==2 and diagnostics['emulator_faults']==0,'Invalid original diagnostics');require(data['sample_rate']==rate and len(data['snapshots'])==18 and data['finite_audio_energy']>0,'Invalid cohort geometry/audio')
    for snapshot in data['snapshots']:
     require({c['core'] for c in snapshot['cores']}=={0,1},'Missing DSP');require(all(0<=v<=0xffffff for c in snapshot['cores'] for k,v in c.items() if k!='core'),'Invalid word')
    data.update(schema='virion-ti2-live-fx-global-context-v1',firmware_sha256=report['firmware_sha256'],diagnostics=diagnostics);target=out/f'context-{rate}.json';write_json(target,data)
    report['runs'].append(dict(name=str(rate),exit=r.returncode,diagnostics=diagnostics,context_sha256=sha256(target),log_sha256=sha256(log)));print(rate,'PASS 36 actual FX global contexts',flush=True)
 finally:
  report['scratch_removed']=not scratch.exists();write_json(out/'receipt.json',report)
if __name__=='__main__':main()
