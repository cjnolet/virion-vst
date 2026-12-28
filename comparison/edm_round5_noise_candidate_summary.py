"""Retain every static Noise Color prototype change and regression, without fitting."""
import json
from pathlib import Path

import numpy as np
from dsp_lab.provenance import sha256, write_json

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT/'private/edm-parity-round5-root'


def main():
    baseline_path = OUT/'noise-color-cutoff-controls.json'
    candidate_path = OUT/'noise-hp-prototype-controls-includes-fixed.json'
    baseline, candidate = [json.loads(p.read_text()) for p in (baseline_path,candidate_path)]
    assert len(baseline['rows']) == len(candidate['rows']) == 18
    rows = []
    for before, after in zip(baseline['rows'],candidate['rows']):
        key = before['color_raw'],before['f1_cutoff_raw']
        assert key == (after['color_raw'],after['f1_cutoff_raw'])
        assert before['valid'] and after['valid'] and after['scratch_removed']
        assert before['patch_sha256'] == after['patch_sha256'] and before['events_sha256'] == after['events_sha256']
        same_original = before['original']['audio_sha256'] == after['original']['audio_sha256']
        same_native = before['native']['audio_sha256'] == after['native']['audio_sha256']
        assert same_original and (key[0]>64 or same_native)
        def bands(row):
            return (np.array(row['native']['band_dbfs_per_channel'])-
                    np.array(row['original']['band_dbfs_per_channel'])).mean(axis=1).tolist()
        rows.append(dict(color_raw=key[0],f1_cutoff_raw=key[1],original_byte_exact_repeat=same_original,
                         native_byte_exact=same_native,before_band_delta_db=bands(before),
                         after_band_delta_db=bands(after),
                         before_regions=before['comparisons'],after_regions=after['comparisons'],
                         before_clipped_samples=before['native']['full']['clipped_samples'],
                         after_clipped_samples=after['native']['full']['clipped_samples']))
    result = dict(scope=__doc__,script_sha256=sha256(Path(__file__)),
                  inputs={p.name:sha256(p) for p in (baseline_path,candidate_path)},
                  observations=['All18 original captures exactly repeat the prior originals.',
                                'All9 white/low native controls remain byte-identical.',
                                'High-color response changes retain a broad level excess near the existing white-noise excess.',
                                'Raw level/spectral regressions remain; supported recurrence is not rejected or promoted from aggregate scores.'],
                  limitations=['48k/static high-color research overlay only; no all-bank/lifecycle/rate/release qualification.',
                               'Different original/native noise streams preclude a sample-exact full-audio claim.',
                               'No level compensation, normalization, alignment or favorable exclusion.'],rows=rows)
    write_json(OUT/'noise-hp-prototype-summary.json',result)
    print('18 controls retained; original repeats18/18; white/low nulls9/9 exact')


if __name__ == '__main__':
    main()
