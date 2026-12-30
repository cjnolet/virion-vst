#!/usr/bin/env python3
"""Read original two-DSP MAIN HP cells/curves across a bounded MIDI cohort.

All output includes private firmware-derived words and must remain local.
This is source-context evidence, not full-preset sound equivalence.
"""
import argparse,json,subprocess,sys
from pathlib import Path
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256,write_json
from extract_effect_presets import extract
from extract_main_highpass import resource

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('firmware','recipe','original-build','diagnostic-include','output'):
        parser.add_argument('--'+name,type=Path,required=True)
    args=parser.parse_args();root=Path(__file__).resolve().parents[1]
    if args.output.exists():raise ValueError('Use a fresh private output directory')
    args.output.mkdir(parents=True);out=args.output.resolve()
    sys.path.insert(0,str(root/'comparison'))
    from reference_diagnostics import check_reference_log
    _,_,memory,provenance=extract(args.firmware.read_bytes())
    recipe=json.loads(args.recipe.read_text());payload=resource(memory)
    (out/'main-highpass.bin').write_bytes(payload)
    report=dict(**provenance,scope='Read-only original two-DSP HP source/curve snapshots across boot/held/controllers/release; no full-preset audio parity',runs=[])
    try:
        with audio_workspace() as scratch:
            obj=scratch/'context.o';binary=scratch/'context'
            compile=recipe['compile'][:];compile[1:1]=['-I'+str(args.diagnostic_include.resolve())]
            compile[compile.index('-o')+1]=str(obj);compile[compile.index('-c')+1]=str(root/'comparison/reference/main_highpass_context.cpp')
            link=recipe['link'][:];link=[str(obj) if x.endswith('/reference.o') else x for x in link];link[link.index('-o')+1]=str(binary)
            for name,command in [('context-build',compile),('context-link',link)]:
                with (out/(name+'.log')).open('w') as log:
                    result=subprocess.run(command,cwd=args.original_build,stdout=log,stderr=subprocess.STDOUT)
                report['runs'].append(dict(name=name,exit=result.returncode,log_sha256=sha256(out/(name+'.log'))))
                if result.returncode:raise RuntimeError(name)
            report.update(binary_sha256=sha256(binary),source_sha256=sha256(root/'comparison/reference/main_highpass_context.cpp'),resource_sha256=sha256(out/'main-highpass.bin'))
            for rate in (44100,48000):
                result=subprocess.run([str(binary),str(args.firmware.resolve()),str(rate)],capture_output=True,text=True,timeout=180)
                log=out/f'context-{rate}.log';log.write_text(result.stdout+result.stderr)
                if result.returncode:raise RuntimeError('Original context capture failed; see private log')
                data=json.loads(next(line for line in result.stdout.splitlines() if line.startswith('{')))
                data.update(schema='virion-ti2-main-highpass-context-v1',firmware_sha256=provenance['firmware_sha256'],diagnostics=check_reference_log(log,require_mmu=True))
                assert len(data['snapshots'])==4 and data['finite_audio_energy']>0
                for snapshot in data['snapshots']:
                    assert {core['core'] for core in snapshot['cores']}=={0,1}
                    for core in snapshot['cores']:
                        assert core['cutoff']==core['aliased_program']==memory['EXTERNAL'][0x4f0bc]
                        assert core['unity']==memory['X'][0x1f04]
                        assert core['rate_word']==memory['EXTERNAL'][0x4f059+(4 if rate==48000 else 0)]
                        assert core['main_cutoff_pointer']==0x4f0bc and core['main_shape']==0x4594cd
                        assert core['curve']==[memory['EXTERNAL'][0x5988e+i] for i in range(258)]
                write_json(out/f'context-{rate}.json',data)
                report['runs'].append(dict(name=str(rate),exit=0,diagnostics=data['diagnostics'],snapshots=8,all_cells_and_curve_match_loader=True,context_sha256=sha256(out/f'context-{rate}.json')))
                print(rate,'PASS original two-DSP HP context',flush=True)
    finally:
        report['scratch_removed']=not scratch.exists();write_json(out/'receipt.json',report)
if __name__=='__main__':main()
