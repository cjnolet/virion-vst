"""Report every EDM candidate outcome; retain regressions and raw metrics."""
import argparse
import json
from pathlib import Path
from statistics import median

from dsp_lab.provenance import sha256, write_json

PRIVATE = Path(__file__).resolve().parents[1] / 'private/edm-parity-256'


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('labels',nargs='+')
    parser.add_argument('--output',default='candidate-comparison-final.json')
    args=parser.parse_args()
    config=json.loads((PRIVATE/'campaign.json').read_text())
    result=dict(scope='Frozen primary chord bank; no normalization, alignment or fitted gain. Aggregate changes are measurements, not a universal parity or release verdict.',
                baseline=config['baseline_commit'],candidate_labels={})
    for label in args.labels:
        assert label.replace('-','').isalnum()
        directory=PRIVATE/label
        assert len(list(directory.glob('bank*-patch*.json')))==256
        rows=[]
        for task in config['preset_tasks']:
            name=task['id']+'.json'
            before=json.loads((PRIVATE/'measurements'/name).read_text())
            after=json.loads((directory/name).read_text())
            assert before['valid'] and after['valid'] and after['scratch_removed']
            assert before['geometry']==after['geometry'] and before['source_sha256']==after['source_sha256']
            assert before['reference_audio_sha256']==after['reference_audio_sha256']
            assert before['resource_sha256']==after['resource_sha256']
            old,new=before['regions']['held'],after['regions']['held']
            rows.append(dict(number=task['number'],id=task['id'],name=task['name'],
                             before_sha256=sha256(PRIVATE/'measurements'/name),after_sha256=sha256(directory/name),
                             exact_native_audio=before['native_audio_sha256']==after['native_audio_sha256'],
                             held_level_before_db=old['level_delta_db'],held_level_after_db=new['level_delta_db'],
                             spectral_before_db=old['spectral_magnitude_rmse_db'],spectral_after_db=new['spectral_magnitude_rmse_db'],
                             native_clips_before=before['native_stats']['clipped_samples'],
                             native_clips_after=after['native_stats']['clipped_samples'],
                             reference_clips=after['reference_stats']['clipped_samples']))
        result['candidate_labels'][label]=dict(valid=len(rows),unchanged=sum(row['exact_native_audio'] for row in rows),
            level_improve=sum(abs(row['held_level_after_db'])<abs(row['held_level_before_db']) for row in rows),
            level_worse=sum(abs(row['held_level_after_db'])>abs(row['held_level_before_db']) for row in rows),
            spectral_improve=sum(row['spectral_after_db']<row['spectral_before_db'] for row in rows),
            spectral_worse=sum(row['spectral_after_db']>row['spectral_before_db'] for row in rows),
            median_abs_held_level_before_db=median(abs(row['held_level_before_db']) for row in rows),
            median_abs_held_level_after_db=median(abs(row['held_level_after_db']) for row in rows),
            median_held_spectral_before_db=median(row['spectral_before_db'] for row in rows),
            median_held_spectral_after_db=median(row['spectral_after_db'] for row in rows),
            native_clipped_presets=sum(row['native_clips_after']>0 for row in rows),
            native_clipped_samples=sum(row['native_clips_after'] for row in rows),
            newly_clipped=[row['number'] for row in rows if not row['native_clips_before'] and row['native_clips_after']],rows=rows)
    write_json(PRIVATE/args.output,result)
    for label,values in result['candidate_labels'].items():
        print(label,{key:value for key,value in values.items() if key!='rows'})
    return 0


if __name__=='__main__':
    raise SystemExit(main())
