#!/usr/bin/env python3
"""Evaluate the fixed HyperLd dispatch contrasts without excluding failures."""
import argparse
import json
from pathlib import Path
import statistics

from dsp_lab.provenance import sha256, write_json


def main(root, output):
    plan = json.loads((root / 'plan.json').read_text())
    initial = json.loads((root / 'initial-receipt.json').read_text())
    resumed = json.loads((root / 'device-resume/receipt.json').read_text())
    assert initial['cleanup_verified'] and resumed['cleanup_verified']
    assert resumed['initial_receipt_sha256'] == sha256(root / 'initial-receipt.json')
    assert initial['all_matching_bank_policies_exact']
    assert resumed['all_planned_captures_complete']
    assert initial['plan_sha256'] == resumed['plan_sha256'] == sha256(root / 'plan.json')
    expected = {case['id'] + f'-p{pair}-' + label for case in plan['cases']
                for pair in range(plan['pairs_per_case']) for label in ('reference', 'candidate')}
    names = initial['captures'] + resumed['captures']
    assert len(names) == len(set(names)) == len(expected) and set(names) == expected
    rows, records = [], []
    totals = {key: 0 for key in ('callbacks', 'execution_overruns', 'finish_misses',
                                'already_late_wakes', 'missing_frames', 'invalid_wall', 'invalid_cpu')}
    for case in plan['cases']:
        pairs = []
        for pair in range(plan['pairs_per_case']):
            members = {}
            for label in ('reference', 'candidate'):
                name = case['id'] + f'-p{pair}-' + label
                path = root / ('device-resume' if name in resumed['captures'] else 'device') / (name + '.json')
                record = json.loads(path.read_text())
                assert record['control_and_polyphony_valid'] and record['audio_matches_own_untimed']
                for key in totals:
                    totals[key] += record['all_callbacks'][key]
                members[label] = record
                records.append((label, record))
            pairs.append(members)
        reductions = {metric: [100 * (1 - pair['candidate'][key] / pair['reference'][key])
                                for pair in pairs]
                      for metric, key in (('process_cpu', 'main_process_cpu_ns'),
                                          ('render_elapsed', 'worker_main_render_ns'))}
        rows.append(dict(id=case['id'], paired_reduction_percent=reductions,
                         median_reduction_percent={key: statistics.median(value)
                                                   for key, value in reductions.items()},
                         cpu_percent_one_core={label: statistics.median(pair[label]['main_process_cpu_percent_one_core']
                                                                        for pair in pairs)
                                               for label in ('reference', 'candidate')},
                         worker_main_over_period={label: [pair[label]['source_meta']['worker_final']['worker_render_over_period'] -
                                                                       pair[label]['source_meta']['worker_before_main']['worker_render_over_period']
                                                          for pair in pairs]
                                                  for label in ('reference', 'candidate')}))
    by_id = {row['id']: row for row in rows}
    small = by_id['final-4n-32']
    controls = [by_id[name] for name in ('dense-control-16n-32', 'native-rate-control-4n-32',
                                        'block128-control-4n')]
    worker_events = {label: dict(
        startup=sum(r['source_meta']['worker_before_main']['worker_render_over_period']
                    for member, r in records if member == label),
        main_and_final_drain=sum(r['source_meta']['worker_final']['worker_render_over_period'] -
                                 r['source_meta']['worker_before_main']['worker_render_over_period']
                                 for member, r in records if member == label))
                     for label in ('reference', 'candidate')}
    eight_original = [r for label, r in records if label == 'reference' and r['case'] == 'rate-only-8n-32']
    eight_final = [r for label, r in records if label == 'candidate' and r['case'] == 'budget-guard-8n-32']
    eight_diagnostic = {key: 100 * (1 - statistics.median(r[key] for r in eight_final) /
                                   statistics.median(r[key] for r in eight_original))
                        for key in ('main_process_cpu_ns', 'worker_main_render_ns')}
    gates = dict(
        complete_fixed_cohort=True,
        candidate_zero_observed_delivery_and_callback_misses=all(r['zero_miss_pass'] for label, r in records if label == 'candidate'),
        entire_cohort_zero_miss=all(r['zero_miss_pass'] for _, r in records),
        candidate_callback_headroom=all(r['callback_headroom_pass'] for label, r in records if label == 'candidate'),
        four_note_cpu_improves_each_pair=all(x > 0 for x in small['paired_reduction_percent']['process_cpu']),
        four_note_cpu_median_reduction_at_least_ten_percent=small['median_reduction_percent']['process_cpu'] >= 10,
        four_note_render_median_not_over_five_percent_worse=small['median_reduction_percent']['render_elapsed'] >= -5,
        control_cpu_and_render_medians_not_over_five_percent_worse=all(
            value >= -5 for row in controls for value in row['median_reduction_percent'].values()),
        controls_no_extra_main_worker_over_period=all(
            all(b <= a for a, b in zip(row['worker_main_over_period']['reference'], row['worker_main_over_period']['candidate']))
            for row in controls))
    gates['eight_note_unpaired_diagnostic_within_five_percent'] = all(x >= -5 for x in eight_diagnostic.values())
    gates['no_additional_main_worker_over_period_events_in_aggregate'] = (
        worker_events['candidate']['main_and_final_drain'] <= worker_events['reference']['main_and_final_drain'])
    write_json(output, dict(
        status='COMPLETE; baseline scheduled-finish miss retained, no universal zero-miss claim',
        source_base=plan['source_base'], plan_sha256=sha256(root / 'plan.json'),
        initial_receipt_sha256=sha256(root / 'initial-receipt.json'),
        resumed_receipt_sha256=sha256(root / 'device-resume/receipt.json'),
        timed_captures=len(names), pairs=len(names)//2, totals=totals, gates=gates, cases=rows,
        worker_over_period_events=worker_events,
        eight_note_unpaired_diagnostic_reduction_percent=eight_diagnostic,
        incomplete_initial_window=initial.get('error'),
        completion_policy='Only the never-attempted final candidate was captured after a separate explicit user grant; all earlier captures retained without retry.',
        scope='Instrumented standalone SDK on MPC XL; no app install/restart, ALSA playback, in-project or listening acceptance.',
        eight_note_limit='Rate-only and budget-guard contrasts are paired separately. Final-vs-original eight-note comparison is an unpaired cross-contrast diagnostic, not a newly measured AB/BA pair.',
        cleanup_verified=True))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    main(args.root.resolve(), args.output.resolve())
