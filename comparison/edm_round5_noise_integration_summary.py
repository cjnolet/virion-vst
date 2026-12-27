"""Summarize TI Noise Color integration and its filter-unit diagnostic controls."""
import json
from pathlib import Path

from dsp_lab.provenance import sha256, write_json

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'private/edm-parity-round5-root'


def main():
    names = ['noise-word-stress-native', 'noise-bank-factorial-full-color',
             'noise-hp-prototype-controls-full-color-source-units',
             'noise-color-cutoff-controls', 'noise-pan-classic-controls',
             'noise-hp-prototype-controls-classic-domain-white-mmu',
             'noise-hp-prototype-controls-classic-domain-sine-mmu',
             'noise-full-bank-resume']
    data = {name: json.loads((OUT / (name + '.json')).read_text()) for name in names}
    stress = data['noise-word-stress-native']
    assert stress['completed'] and stress['scratch_removed'] and stress['native_kernel']
    assert stress['original_outputs_exactly_repeat_prior_stress']
    assert len(stress['rows']) == 635
    assert sum(r['samples'] for r in stress['rows']) == 20320
    assert max(r['max_abs_lsb'] for r in stress['rows']) == 0
    assert sha256(ROOT / 'comparison/reference/noise_color_native_probe.hpp') == stress['native_adapter_sha256']
    baseline = data['noise-color-cutoff-controls']['rows']
    corrected = data['noise-hp-prototype-controls-full-color-source-units']['rows']
    assert len(baseline) == len(corrected) == 18
    controls = []
    for a, b in zip(baseline, corrected):
        assert a['valid'] and b['valid'] and a['scratch_removed'] and b['scratch_removed']
        key = a['color_raw'], a['f1_cutoff_raw']
        assert key == (b['color_raw'], b['f1_cutoff_raw'])
        assert a['patch_sha256'] == b['patch_sha256'] and a['events_sha256'] == b['events_sha256']
        assert a['original']['audio_sha256'] == b['original']['audio_sha256']
        controls.append(dict(color_raw=key[0], cutoff_raw=key[1],
                             before=a['comparisons'], after=b['comparisons'],
                             original_exact_repeat=True))
    unit_controls = []
    for source in ('white', 'sine'):
        rows = data['noise-hp-prototype-controls-classic-domain-' + source + '-mmu']['rows']
        assert len(rows) == 3
        for row in rows:
            assert row['valid'] and row['scratch_removed']
            before = next((a for a in baseline if a['color_raw'] == 64 and
                           a['f1_cutoff_raw'] == row['f1_cutoff_raw']), None) if source == 'white' else None
            if source == 'sine' and row['f1_cutoff_raw'] == 127:
                before = next(a for a in data['noise-pan-classic-controls']['rows'] if a['pan_raw'] == 64)
            if before:
                assert before['patch_sha256'] == row['patch_sha256']
                assert before['events_sha256'] == row['events_sha256']
                assert before['original']['audio_sha256'] == row['original']['audio_sha256']
            unit_controls.append(dict(source=source, cutoff_raw=row['f1_cutoff_raw'],
                                      original_exact_repeat=True if before else None,
                                      native_byte_exact=(before['native']['audio_sha256'] == row['native']['audio_sha256']) if before else None,
                                      before=before['comparisons'] if before else None,
                                      after=row['comparisons']))
    factorial = data['noise-bank-factorial-full-color']
    incremental = []
    for row in factorial['rows']:
        a = row['candidates']['source-units-only-bank']
        b = row['candidates']['full-color-source-units-bank']
        incremental.append(dict(number=row['number'], name=row['name'],
                                byte_exact=a['native_audio_sha256'] == b['native_audio_sha256'],
                                source_only_regions=a['regions'], full_color_regions=b['regions']))
    assert len(incremental) == 256
    resume = data['noise-full-bank-resume']
    assert resume['completed'] and resume['scratch_removed'] and resume['no_completed_case_repeated']
    fm_controls = []
    for label, baseline_name in [('full-color-fm-triangle0', 'noise-fm-triangle-volume0-controls'),
                                 ('full-color-fm-noise0', 'noise-fm-noise-volume0-controls'),
                                 ('full-color-fm-noise127', 'noise-fm-noise-volume127-controls')]:
        candidate_name = 'noise-hp-prototype-controls-' + label
        for name in (baseline_name, candidate_name):
            data[name] = json.loads((OUT / (name + '.json')).read_text())
            names.append(name)
        before, after = (data[n]['rows'] for n in (baseline_name, candidate_name))
        assert len(before) == len(after) == 3
        for a, b in zip(before, after):
            assert a['valid'] and b['valid'] and a['scratch_removed'] and b['scratch_removed']
            assert a['color_raw'] == b['color_raw'] and a['f1_cutoff_raw'] == b['f1_cutoff_raw'] == 127
            assert a['patch_sha256'] == b['patch_sha256'] and a['events_sha256'] == b['events_sha256']
            assert a['original']['audio_sha256'] == b['original']['audio_sha256']
            native_exact = a['native']['audio_sha256'] == b['native']['audio_sha256']
            if label == 'full-color-fm-triangle0':
                assert native_exact
            fm_controls.append(dict(condition=label, color_raw=a['color_raw'],
                                    original_exact_repeat=True, native_byte_exact=native_exact,
                                    before=a['comparisons'], after=b['comparisons']))
    report = dict(scope=__doc__, script_sha256=sha256(Path(__file__)),
                  input_sha256={n: sha256(OUT / (n + '.json')) for n in names},
                  baseline_commit=factorial['baseline_commit'], controls=controls,
                  exact_component_outputs=20320, component_max_abs_lsb=0,
                  filter_unit_controls=unit_controls, bank_summary=factorial['summary'],
                  fm_controls=fm_controls,
                  incremental_full_color_changes=sum(not r['byte_exact'] for r in incremental),
                  incremental_rows=incremental,
                  findings=[
                      'The exact word component remains separate from complete-engine fidelity.',
                      'HP feedback must subtract before coefficient truncation; the initial 2LSB error is diagnosed, not waived.',
                      'The first filter-unit guard did not admit Classic/noise; its null result did not test the intended intervention.',
                      'The corrected guard changes native quantization, but does not resolve the broad white-noise level error.',
                      'All 256 bank rows and all raw region regressions remain; no score-only rejection or promotion.',
                      'BodyROX is byte-identical in this Noise Color/source-unit bank intervention.'
                  ],
                  limitations=[
                      'Original reference is calibrated software, not a physical TI2.',
                      'Static 48kHz private overlay; dynamic Color, other rates and graph block/idle/reset cadence remain unqualified.',
                      'Private coefficient observations are not a distributable resource design.',
                      'No normalization, fitted gain/delay/pitch, limiter or preset exceptions.',
                      'No shipping DSP edit, CPU claim, device action or parity/release acceptance.'
                  ])
    write_json(OUT / 'noise-integration-summary.json', report)
    print('18 repeated-original controls; 6 corrected-admission controls; 256 valid bank cases; all regressions retained')


if __name__ == '__main__':
    main()
