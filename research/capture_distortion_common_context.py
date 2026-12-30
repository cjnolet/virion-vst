#!/usr/bin/env python3
"""Capture actual two-DSP rate/noise/note source cells through a read-only observer.

Output contains private original runtime words; keep it local and ignored.
"""
import argparse,json,subprocess,sys
from pathlib import Path
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('firmware','recipe','original-build','diagnostic-include','output'):
        parser.add_argument('--'+name,type=Path,required=True)
    args=parser.parse_args();root=Path(__file__).resolve().parents[1]
    if args.output.exists():raise ValueError('Use a fresh private output directory')
    args.output.mkdir(parents=True);out=args.output.resolve()
    sys.path.insert(0,str(root/'comparison'))
    from reference_diagnostics import check_reference_log
    recipe=json.loads(args.recipe.read_text())
    report=dict(scope='Read-only two-DSP additional common distortion wave/folding/rectifier neighborhoods and actual selector/control owner words; no full graph or audio parity claim',runs=[],
                firmware_sha256=sha256(args.firmware),recipe_sha256=sha256(args.recipe),
                observer_sha256=sha256(root/'comparison/reference/distortion_common_context.cpp'),
                diagnostic_header_sha256=sha256(args.diagnostic_include/'virusLib/device.h'))
    try:
        with audio_workspace() as scratch:
            obj=scratch/'context.o';binary=scratch/'context'
            compile=recipe['compile'][:];compile[1:1]=['-I'+str(args.diagnostic_include.resolve())]
            compile[compile.index('-o')+1]=str(obj);compile[compile.index('-c')+1]=str(root/'comparison/reference/distortion_common_context.cpp')
            link=[str(obj) if x.endswith('/reference.o') else x for x in recipe['link']]
            link[link.index('-o')+1]=str(binary)
            libraries=[Path(x) if Path(x).is_absolute() else args.original_build/Path(x) for x in link if x.endswith(('.a','.dylib'))]
            report['libraries_sha256']={str(p.resolve()):sha256(p) for p in libraries if p.is_file()}
            assert report['libraries_sha256'], 'No linked original libraries recorded'
            for name,command in [('context-build',compile),('context-link',link)]:
                with (out/(name+'.log')).open('w') as log:
                    result=subprocess.run(command,cwd=args.original_build,stdout=log,stderr=subprocess.STDOUT)
                report['runs'].append(dict(name=name,exit=result.returncode,log_sha256=sha256(out/(name+'.log'))))
                if result.returncode:raise RuntimeError(name)
            report['binary_sha256']=sha256(binary)
            for rate in (44100,48000):
                result=subprocess.run([str(binary),str(args.firmware.resolve()),str(rate)],capture_output=True,text=True,timeout=180)
                log=out/f'context-{rate}.log';log.write_text(result.stdout+result.stderr)
                if result.returncode or result.stderr:raise RuntimeError('Original context capture failed or wrote stderr; see private log')
                data=json.loads(next(line for line in result.stdout.splitlines() if line.startswith('{')))
                diagnostics=check_reference_log(log,require_mmu=True)
                assert diagnostics['mmu_mappings']==2 and diagnostics['emulator_faults']==0
                assert data['sample_rate']==rate and len(data['snapshots'])==28 and data['finite_audio_energy']>0
                assert all(len(core['words'])==863 for snapshot in data['snapshots'] for core in snapshot['cores'])
                data.update(schema='virion-ti2-distortion-common-context-v1',firmware_sha256=report['firmware_sha256'],diagnostics=diagnostics)
                target=out/f'context-{rate}.json';write_json(target,data)
                report['runs'].append(dict(name=str(rate),exit=0,diagnostics=diagnostics,snapshots=56,context_sha256=sha256(target)))
                print(rate,'PASS read-only two-DSP contexts',flush=True)
    finally:
        report['scratch_removed']=not scratch.exists();write_json(out/'receipt.json',report)
if __name__=='__main__':main()
