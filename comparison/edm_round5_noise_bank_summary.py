"""All-preset Noise Color factorial, retaining every region, floor and regression."""
import argparse
import collections
import json
from pathlib import Path

from dsp_lab.provenance import sha256,write_json

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'private/edm-parity-round5-root'


def direction(before,after,absolute=False):
    if before is None or after is None:return 'undefined'
    if absolute:before,after=abs(before),abs(after)
    return 'improve' if after<before else 'regress' if after>before else 'same'


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--labels',nargs='+',default=['source-units-only-bank','source-units-high-bank'])
    parser.add_argument('--output',default='noise-bank-factorial.json')
    args=parser.parse_args();assert Path(args.output).name==args.output
    assert all(label.replace('-','').isalnum() for label in args.labels)
    config=json.loads((OUT/'campaign.json').read_text())
    rows=[];pairs=set()
    for number in range(1,257):
        taskpath=ROOT/f'private/edm-parity-round5-256/tasks/{number:03}.json'
        task=json.loads(taskpath.read_text());basepath=Path(task['measurement']);baseline=json.loads(basepath.read_text())
        assert baseline['valid']
        pairs.add((task['canonical_sha256'],task['reference_audio_sha256']))
        selected={str(k):task['raw_version12'][k] for k in [10,27,33,36,37,39,50,51,52,53,91,162,228,229,282,504,505,506]}
        row=dict(number=number,id=task['id'],name=task['name'],task_sha256=sha256(taskpath),
                 raw_controls=selected,baseline_measurement_sha256=sha256(basepath),
                 baseline_regions=baseline['regions'],candidates={})
        for label in args.labels:
            path=OUT/('noise-bank-'+label)/(task['id']+'.json');candidate=json.loads(path.read_text())
            assert candidate['valid'] and candidate['scratch_removed']
            for key in ('source_sha256','reference_audio_sha256','resource_sha256','geometry','host_bpm'):
                assert baseline[key]==candidate[key],(number,label,key)
            assert candidate['resource_sha256']==config['resource_sha256']
            changes={region:dict(level=direction(baseline['regions'][region]['level_delta_db'],values['level_delta_db'],True),
                                 spectral=direction(baseline['regions'][region]['spectral_magnitude_rmse_db'],values['spectral_magnitude_rmse_db']))
                     for region,values in candidate['regions'].items()}
            row['candidates'][label]=dict(measurement_sha256=sha256(path),regions=candidate['regions'],directions=changes,
                                          native_audio_sha256=candidate['native_audio_sha256'],
                                          byte_exact=baseline['native_audio_sha256']==candidate['native_audio_sha256'])
        rows.append(row)
    assert len(rows)==256 and len(pairs)==249
    summary={}
    for label in args.labels:
        entries=[r['candidates'][label] for r in rows]
        summary[label]=dict(valid=256,byte_exact=sum(e['byte_exact'] for e in entries),
            changed=sum(not e['byte_exact'] for e in entries),
            directions={region:{metric:dict(collections.Counter(e['directions'][region][metric] for e in entries))
                                for metric in ('level','spectral')} for region in ('full','attack','held','release')},
            baseline_rail_presets=sum(r['baseline_regions']['full']['candidate']['clipped_samples']>0 for r in rows),
            candidate_rail_presets=sum(e['regions']['full']['candidate']['clipped_samples']>0 for e in entries),
            baseline_clipped_samples=sum(r['baseline_regions']['full']['candidate']['clipped_samples'] for r in rows),
            candidate_clipped_samples=sum(e['regions']['full']['candidate']['clipped_samples'] for e in entries))
    report=dict(scope=__doc__,script_sha256=sha256(Path(__file__)),baseline_commit=config['baseline_commit'],
                cases=256,independent_canonical_reference_pairs=249,summary=summary,rows=rows,
                interpretation='Exploratory same-input factorial; no aggregate admission, parity, CPU or hardware claim. All raw regressions remain.',
                normalization='none',offset_frames=0)
    write_json(OUT/args.output,report)
    print(json.dumps(summary,indent=2))


if __name__=='__main__':main()
