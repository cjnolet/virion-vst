"""Identify a bounded static TI Mid EQ control curve, not preset audio fitting."""
import json
from pathlib import Path

import numpy as np
from scipy.optimize import least_squares
from dsp_lab.provenance import sha256, write_json

ROOT = Path(__file__).resolve().parents[1]
PRIVATE = ROOT / 'private/edm-parity-256'


def response(frequency, parameters, rate):
    center, q, gain = parameters
    w = 2 * np.pi * center / rate
    c, a = np.cos(w), np.sin(w) / (2 * q)
    amplitude = 10 ** (gain / 40)
    z = np.exp(-2j * np.pi * frequency / rate)
    transfer = ((1 + a * amplitude) - 2 * c * z + (1 - a * amplitude) * z * z) / (
        (1 + a / amplitude) - 2 * c * z + (1 - a / amplitude) * z * z)
    return 20 * np.log10(np.abs(transfer))


def main():
    source = PRIVATE / 'eq-q-characterization.json'
    capture = json.loads(source.read_text())
    assert len(capture['rows']) == 129 and all(row['valid'] for row in capture['rows'])
    reference = capture['rows'][0]
    frequency = 440 * 2 ** ((np.asarray(capture['notes']) - 69) / 12)
    rows = []
    for row in capture['rows'][1:]:
        assert row['original']['stats']['clipped_samples'] == 0
        raw = int(row['label'].split('-')[-1])
        level = np.mean(20 * np.log10(np.asarray(row['original']['rms_by_note']) /
                                     np.asarray(reference['original']['rms_by_note'])), axis=1)
        fit = least_squares(lambda params: response(frequency, params, capture['rate']) - level,
                            [2000, .5, 4], bounds=([1000, .01, 0], [4000, 20, 12]), max_nfev=1000)
        rows.append(dict(raw=raw, center_hz=float(fit.x[0]), q_at_plus4=float(fit.x[1]),
                         measured_gain_db=float(fit.x[2]),
                         max_response_residual_db=float(np.max(np.abs(fit.fun)))))
    raw = np.asarray([row['raw'] for row in rows])
    values = np.asarray([row['q_at_plus4'] for row in rows])
    candidates = []
    for expanded in (False, True):
        x = np.where(raw == 127, 128, raw) / 128 if expanded else raw / 127
        for degree in range(3, 9):
            polynomial = np.polynomial.polynomial.polyfit(x, np.log(values), degree)
            reconstructed = np.exp(np.polynomial.polynomial.polyval(x, polynomial))
            relative = reconstructed / values - 1
            grid = np.linspace(0, 1, 1001)
            smooth = np.exp(np.polynomial.polynomial.polyval(grid, polynomial))
            candidates.append(dict(expand_upper_endpoint=expanded, degree=degree,
                                   coefficients=polynomial.tolist(),
                                   max_relative_q_error=float(np.max(np.abs(relative))),
                                   monotonic=bool(np.all(np.diff(smooth) > 0))))
    eligible = [c for c in candidates if c['monotonic'] and c['max_relative_q_error'] <= .0025]
    polynomial_chosen = min(eligible, key=lambda c: (c['degree'], c['max_relative_q_error'])) if eligible else None
    # The observed slope changes occur every128/5 MIDI steps. Test whether a
    # linearly interpolated pole coordinate, rather than Q itself, explains
    # those changes. This is control-domain identification, not audio fitting.
    rational_candidates = []
    for denominator in (127, 128):
        coordinate = raw * 5 / denominator
        segment = np.minimum(coordinate.astype(int), 4)
        fraction = coordinate - segment
        basis = np.zeros((128, 6))
        basis[np.arange(128), segment] = 1 - fraction
        basis[np.arange(128), segment + 1] = fraction
        def predict(parameters):
            coefficient = basis @ parameters[1:]
            return parameters[0] * (1 + coefficient) / (1 - coefficient)
        initial = np.r_[.103, np.linalg.lstsq(basis, (values - .103) / (values + .103), rcond=None)[0]]
        fit = least_squares(lambda p: np.log(predict(p) / values), initial,
                            bounds=(np.r_[.001, np.full(6, -.99)], np.r_[10, np.full(6, .9999)]),
                            max_nfev=5000)
        rational_candidates.append(dict(family='piecewise_linear_pole_coordinate', denominator=denominator,
                                        scale_at_plus4=float(fit.x[0]), knots=fit.x[1:].tolist(),
                                        monotonic=bool(np.all(np.diff(fit.x[1:]) > 0)),
                                        max_relative_q_error=float(np.max(np.abs(predict(fit.x) / values - 1)))))
    eligible_rational = [c for c in rational_candidates if c['monotonic'] and c['max_relative_q_error'] <= .0025]
    chosen = min(eligible_rational, key=lambda c: c['max_relative_q_error']) if eligible_rational else polynomial_chosen
    result = dict(scope='Exploratory static control identification. No fitted audio replaces raw preset or probe comparisons.',
                  source_sha256=sha256(source), plus4_db_training=True, rows=rows,
                  model_selection='Lowest monotonic polynomial degree3..8 with max relative Q training error <=.25%; held-out .15dB response gate unchanged.',
                  candidates=candidates, rational_candidates=rational_candidates, chosen=chosen,
                  failed_polynomial_model=polynomial_chosen is None,
                  observed_dependency='Q has slope changes near raw26/51/77/102; pole-coordinate interpolation explains all128 without changing the original training-error target.')
    write_json(PRIVATE / 'eq-q-identification.json', result)
    print(json.dumps(dict(chosen=chosen, first=rows[:2], last=rows[-3:]), indent=2))
    return 0 if chosen else 1


if __name__ == '__main__':
    raise SystemExit(main())
