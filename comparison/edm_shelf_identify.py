"""TI-only shelf control identification; never fit factory-preset output."""
import argparse
import json
from pathlib import Path

import numpy as np
from scipy.optimize import least_squares
from dsp_lab.provenance import sha256, write_json

PRIVATE = Path(__file__).resolve().parents[1] / 'private/edm-parity-256'


def response(frequency, pole, raw_gain, rate, high):
    z = np.exp(-2j * np.pi * frequency / rate)
    branch = ((1 + pole) * .5 * (1 - z) if high else
              (1 - pole) * .5 * (1 + z)) / (1 - pole * z)
    # Test the independently observed octave-based gain convention. Stored
    # native quarter-dB fields are carriers; they are not rewritten here.
    gain = 2 ** ((128 if raw_gain == 127 else raw_gain) / 24 - 64 / 24)
    return 20 * np.log10(np.abs(1 + (gain - 1) * branch))


def main():
    result = dict(scope='Exploratory TI shelf-control model, not recovered firmware arithmetic or fitted preset sound.',
                  gain_hypothesis='linear amplitude exp2((expandedRawGain-64)/24)',
                  interpolation='Linear interpolation of log effective bilinear pole frequency against raw frequency.',
                  profiles={})
    for rate in (44100, 48000):
        source = PRIVATE / f'eq-shelf-training-{rate}.json'
        capture = json.loads(source.read_text())
        assert len(capture['rows']) == 21 and all(row['valid'] and row['scratch_removed'] for row in capture['rows'])
        frequency = 440 * 2 ** ((np.asarray(capture['notes']) - 69) / 12)
        flat = np.asarray(capture['rows'][0]['original']['rms_by_note'])
        rows = []
        for row in capture['rows'][1:]:
            high = row['label'].startswith('high')
            raw_frequency = row['edits']['174' if high else '173']
            raw_gain = row['edits']['224' if high else '223']
            observed = np.mean(20 * np.log10(np.asarray(row['original']['rms_by_note']) / flat), axis=1)
            fit = least_squares(lambda x: response(frequency, x[0], raw_gain, rate, high) - observed,
                                [.8 if high else .99], bounds=([-.999999], [.999999]))
            pole = float(fit.x[0])
            effective_frequency = rate / np.pi * np.arctan((1 - pole) / (1 + pole))
            rows.append(dict(band='high' if high else 'low', raw_frequency=raw_frequency,
                             raw_gain=raw_gain, pole=pole, effective_frequency_hz=float(effective_frequency),
                             maximum_response_error_db=float(np.max(np.abs(fit.fun)))))
        result['profiles'][str(rate)] = dict(source_sha256=sha256(source), rows=rows)
    write_json(PRIVATE / 'eq-shelf-control-model.json', result)
    for rate, profile in result['profiles'].items():
        print(rate, 'max training response error', max(row['maximum_response_error_db'] for row in profile['rows']))
    return 0


def validate(version='', regression=False):
    result = dict(scope=('Previously used shelf cohort, freshly rerendered as a regression check; not independent validation.' if regression else
                         'Independent, raw EQ-on/flat response validation of the frozen native shelf candidate.'),
                  target_db=.15, normalization='none', profiles={})
    for rate in (44100, 48000):
        prefix='eq-shelf-regression-' if regression else 'eq-shelf-heldout-'
        source = PRIVATE / f'{prefix}{version + "-" if version else ""}{rate}.json'
        capture = json.loads(source.read_text())
        assert len(capture['rows']) == (34 if version and not regression else 81) and all(row['valid'] and row['scratch_removed'] for row in capture['rows'])
        flat = capture['rows'][0]
        rows = []
        for row in capture['rows'][1:]:
            responses = {side: np.mean(20 * np.log10(np.asarray(row[side]['rms_by_note']) /
                                                    np.asarray(flat[side]['rms_by_note'])), axis=1)
                         for side in ('original', 'native')}
            error = responses['native'] - responses['original']
            linear = not any(row[side]['stats']['clipped_samples'] or flat[side]['stats']['clipped_samples']
                             for side in ('original', 'native'))
            maximum = float(np.max(np.abs(error)))
            rows.append(dict(label=row['label'], output_without_rails=linear, maximum_response_error_db=maximum,
                             original_response_db=responses['original'].tolist(),
                             native_response_db=responses['native'].tolist(),
                             passed=linear and maximum<=.15))
        result['profiles'][str(rate)] = dict(source_sha256=sha256(source), native_sha256=capture['native_sha256'],
                                            passed=sum(row['passed'] for row in rows), total=len(rows), rows=rows)
        if version and not regression:
            result['profiles'][str(rate)].update(
                core_passed=sum(row['passed'] for row in rows if not row['label'].startswith('boundary-')),
                core_total=sum(not row['label'].startswith('boundary-') for row in rows),
                boundary_passed=sum(row['passed'] for row in rows if row['label'].startswith('boundary-')),
                boundary_total=sum(row['label'].startswith('boundary-') for row in rows))
    write_json(PRIVATE / f'{prefix}{version + "-" if version else ""}summary.json', result)
    for rate, profile in result['profiles'].items():
        print(rate, profile['passed'], '/', profile['total'],
              'worst', max(row['maximum_response_error_db'] for row in profile['rows']))
    return 0 if all(profile['passed']==profile['total'] for profile in result['profiles'].values()) else 1


def headroom():
    result=dict(scope='Source-level intervention, each with its own flat reference. Level dependence does not identify the first nonlinear stage.',profiles={})
    for rate in (44100,48000):
        source=PRIVATE/f'eq-shelf-headroom-{rate}.json'
        capture=json.loads(source.read_text())
        assert len(capture['rows'])==20 and all(row['valid'] and row['scratch_removed'] for row in capture['rows'])
        indexed={row['label']:row for row in capture['rows']}
        records=[]
        for band in ('low','high'):
            for gain in (112,127):
                responses={}
                for volume in (64,48,32,16):
                    row=indexed[f'{band}-g{gain}-v{volume}'];flat=indexed[f'flat-v{volume}']
                    responses[volume]={side:np.mean(20*np.log10(np.asarray(row[side]['rms_by_note'])/
                                                               np.asarray(flat[side]['rms_by_note'])),axis=1)
                                       for side in ('original','native')}
                records.append(dict(band=band,raw_gain=gain,
                    original_max_response_shift_64_to_48_db=float(np.max(np.abs(responses[64]['original']-responses[48]['original']))),
                    original_max_response_shift_48_to_16_db=float(np.max(np.abs(responses[48]['original']-responses[16]['original']))),
                    native_max_response_shift_64_to_48_db=float(np.max(np.abs(responses[64]['native']-responses[48]['native']))),
                    responses_by_volume={str(volume):{side:response.tolist() for side,response in values.items()}
                                         for volume,values in responses.items()}))
        result['profiles'][str(rate)]=dict(source_sha256=sha256(source),rows=records)
    write_json(PRIVATE/'eq-shelf-headroom-summary.json',result)
    for rate,profile in result['profiles'].items():
        print(rate,[(row['band'],row['raw_gain'],row['original_max_response_shift_64_to_48_db']) for row in profile['rows']])
    return 0


if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--validate',action='store_true')
    parser.add_argument('--validate-v4',action='store_true')
    parser.add_argument('--regression-v4',action='store_true')
    parser.add_argument('--headroom',action='store_true')
    args=parser.parse_args()
    raise SystemExit(headroom() if args.headroom else validate('v4', True) if args.regression_v4 else validate('v4') if args.validate_v4 else validate() if args.validate else main())
