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
    parser.add_argument('--observer',type=Path,help='TI2 read-only observer source; defaults to rate_context.cpp')
    args=parser.parse_args();root=Path(__file__).resolve().parents[1]
    observer=(args.observer or root/'comparison/reference/rate_context.cpp').resolve()
    if args.output.exists():raise ValueError('Use a fresh private output directory')
    args.output.mkdir(parents=True);out=args.output.resolve()
    sys.path.insert(0,str(root/'comparison'))
    from reference_diagnostics import check_reference_log
    recipe=json.loads(args.recipe.read_text())
    report=dict(scope='Read-only original two-DSP rate/noise/note source-cell contexts; no audio parity, exact retirement timestamp or hardware claim',runs=[],
                firmware_sha256=sha256(args.firmware),recipe_sha256=sha256(args.recipe),
                observer_sha256=sha256(observer),
                diagnostic_header_sha256=sha256(args.diagnostic_include/'virusLib/device.h'))
    try:
        with audio_workspace() as scratch:
            obj=scratch/'context.o';binary=scratch/'context'
            compile=recipe['compile'][:];compile[1:1]=['-I'+str(args.diagnostic_include.resolve())]
            compile[compile.index('-o')+1]=str(obj);compile[compile.index('-c')+1]=str(observer)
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
                if result.returncode:raise RuntimeError('Original context capture failed; see private log')
                data=json.loads(next(line for line in result.stdout.splitlines() if line.startswith('{')))
                diagnostics=check_reference_log(log,require_mmu=True)
                assert diagnostics['mmu_mappings']==2 and diagnostics['emulator_faults']==0
                assert data['sample_rate']==rate and len(data['snapshots'])==4 and data['finite_audio_energy']>0
                if 'single_readback_count' in data:
                    assert data['single_readback_count']>0
                    assert all(len(c['part_descriptors'])==len(c['part_identities'])==16 and all(0<=v<=0xffffff for key in ('part_descriptors','part_identities') for v in c[key]) for epoch in data['snapshots'] for c in epoch['cores'])
                for snapshot in data['snapshots']:
                    assert {core['core'] for core in snapshot['cores']}=={0,1}
                    for core in snapshot['cores']:
                        assert len(core['negative_note_x48390'])==len(core['note_x48490'])==16
                        assert all(0<=v<=0xffffff for key,v in core.items() if key not in ('core','negative_note_x48390','note_x48490','part_descriptors','part_identities'))
                data.update(schema='virion-ti2-single-identity-context-v1' if 'single_readback_count' in data else 'virion-ti2-live-rate-context-v1',firmware_sha256=report['firmware_sha256'],diagnostics=diagnostics)
                target=out/f'context-{rate}.json';write_json(target,data)
                report['runs'].append(dict(name=str(rate),exit=0,diagnostics=diagnostics,snapshots=8,context_sha256=sha256(target)))
                print(rate,'PASS read-only two-DSP contexts',flush=True)
    finally:
        report['scratch_removed']=not scratch.exists();write_json(out/'receipt.json',report)
if __name__=='__main__':main()
