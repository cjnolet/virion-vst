#!/usr/bin/env python3
"""HyperLd QR workload checks for the maintained instrumented SDK probe.

DSP Lab supplies clocks, cadence, PCM capture, workspaces, provenance and paired
statistics. This adapter owns Virion's preset/bank expectations and interpretation.
It does not install plugins, operate transport or implement a remote transport.
"""
import argparse
import csv
import gzip
import hashlib
import io
import json
import os
from pathlib import Path
import subprocess

import numpy as np
from dsp_lab import metrics
from dsp_lab.benchmark import paired_order, summarize_pairs
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace


def arguments(case, variant, mode, rows, audio):
    return [case['scenario'], str(case['rate']), str(case['block']),
            str(case['configured']), str(case['unison']), str(case['notes']),
            str(case['callbacks']), str(case['warmup']), str(case['adaptive']),
            str(variant['workers']), mode, case['pattern'], str(rows), str(audio)]


def validate_hyper(meta, case, variant):
    banks = 1 if variant['role'] == 'baseline' else variant['workers']
    expected_notes = min(case['notes'], 4 * banks)
    required = dict(scenario='factory148', rate=case['rate'],
                    delivered_block=case['block'], configured_block=128,
                    unison_requested=0, notes_requested=case['notes'],
                    workers=variant['workers'], adaptive=1,
                    callbacks=case['callbacks'], warmup_callbacks=case['warmup'], pattern=case['pattern'],
                    audible_unison_final=2, portamento_final=1,
                    key_mode_final=0, arp_mode_final=0,
                    note_limit_per_bank=4, active_banks=banks,
                    native_resources_loaded=True)
    for key, value in required.items():
        if meta.get(key) != value:
            raise ValueError(f'HyperLd control/admission mismatch: {key}: {meta.get(key)!r} != {value!r}')
    final = meta['worker_final']
    if not meta['main_process_cpu_valid'] or not meta['drained_process_cpu_valid']:
        raise ValueError('Whole-process CPU clock is invalid')
    if final['final_active_notes'] != expected_notes or final['final_synthesis_voices'] != 2 * expected_notes:
        raise ValueError('HyperLd did not retain the expected notes and synthesis lanes')
    if final['submitted'] != final['completed']:
        raise ValueError('Final SDK worker partition is incomplete')
    if case['pattern'] == 'held' and expected_notes == case['notes'] and final['requests_with_voice_steals']:
        raise ValueError('A fitting held HyperLd chord caused a voice steal')


def analyze(meta, raw_csv, raw_pcm, case, variant):
    """Check every Virion callback row; keep wake lateness and work overruns separate."""
    validate_hyper(meta, case, variant)
    rows = [{key: int(value) for key, value in row.items()}
            for row in csv.DictReader(io.StringIO(raw_csv.decode()))]
    count = case['callbacks'] + case['warmup']
    if len(rows) != count or [row['ordinal'] for row in rows] != list(range(count)):
        raise ValueError('Missing, duplicate or reordered callback rows')
    for index, row in enumerate(rows):
        if row['frame'] != index * case['block'] or row['main'] != int(index >= case['warmup']):
            raise ValueError('Incorrect callback frame/phase partition')
        if row['expected'] != row['delivered'] + row['missing']:
            raise ValueError('Callback delivery partition is incomplete')
    if len(raw_pcm) != count * case['block'] * 8:
        raise ValueError('Incomplete stereo Float32 capture')
    pcm = np.frombuffer(raw_pcm, dtype='<f4').reshape(-1, 2)
    if not np.isfinite(pcm).all():
        raise ValueError('Nonfinite output')
    final = meta['worker_final']
    period = 1e9 * case['block'] / case['rate']
    paced = meta['mode'] == 'paced'

    def phase(selected):
        wall = np.array([row['wall_ns'] for row in selected], dtype=np.float64)
        finish = [row for row in selected if paced and row['finish_ns'] > row['deadline_ns']]
        return dict(callbacks=len(selected),
                    invalid_wall=sum(not row['wall_valid'] for row in selected),
                    invalid_cpu=sum(not row['cpu_valid'] for row in selected),
                    execution_overruns=sum(row['wall_valid'] and row['wall_ns'] > period for row in selected),
                    finish_misses=len(finish),
                    already_late_wakes=sum(row['wake_ns'] >= row['deadline_ns'] for row in finish),
                    missing_frames=sum(row['missing'] for row in selected),
                    missing_callbacks=sum(row['missing_callbacks'] for row in selected),
                    rescued_blocks=sum(row['rescued_blocks'] for row in selected),
                    callback_wall_p99_ns=float(np.quantile(wall, .99)),
                    callback_wall_max_ns=float(wall.max()),
                    callback_wall_mean_ns=float(wall.mean()),
                    playback_delays=sorted(set(row['playback_delay'] for row in selected)),
                    observed_active_notes=sorted(set(row['active_notes_best_effort'] for row in selected)),
                    max_pending=max(row['pending_best_effort'] for row in selected))

    all_rows = phase(rows)
    startup, main = phase(rows[:case['warmup']]), phase(rows[case['warmup']:])
    checks = {'execution_overruns_including_warmup': all_rows['execution_overruns'],
              'finish_deadline_misses_including_warmup': all_rows['finish_misses'],
              'invalid_wall_clocks': all_rows['invalid_wall'], 'invalid_cpu_clocks': all_rows['invalid_cpu']}
    if any(meta[name] != value for name, value in checks.items()):
        raise ValueError('Independent C++/CSV counter calculations disagree')
    if final['missing_frames'] != all_rows['missing_frames'] or final['missing_callbacks'] != all_rows['missing_callbacks']:
        raise ValueError('Raw callback rows disagree with cumulative missing-output counters')
    errors = {name: final[name] for name in ('missing_frames', 'missing_callbacks', 'stale_frames',
              'rejected_requests', 'rejected_frames', 'dropped_response_frames', 'expired_frames_skipped')}
    zero_miss = (paced and not any(errors.values()) and not all_rows['execution_overruns'] and
                 not all_rows['finish_misses'] and not all_rows['invalid_wall'] and not all_rows['invalid_cpu'])
    worker_ns = final['worker_render_ns'] - meta['worker_before_main']['worker_render_ns']
    return dict(control_and_polyphony_valid=True, timed=paced, zero_miss_pass=zero_miss,
                callback_headroom_pass=zero_miss and all_rows['callback_wall_p99_ns'] <= .8 * period,
                period_ns=period, startup=startup, main=main, all_callbacks=all_rows,
                worker_errors=errors, worker_main_render_ns=worker_ns,
                worker_main_render_fraction=worker_ns / (case['callbacks'] * period),
                main_process_cpu_ns=meta['main_process_cpu_ns'],
                main_process_cpu_percent_one_core=100 * meta['main_process_cpu_ns'] / meta['main_process_wall_ns'],
                drained_process_cpu_ns=meta['drained_process_cpu_ns'],
                drained_process_cpu_percent_one_core=100 * meta['drained_process_cpu_ns'] / meta['drained_process_wall_ns'],
                output_sha256=hashlib.sha256(raw_pcm).hexdigest(),
                output_peak=float(np.abs(pcm).max()), output_rms=metrics.rms(pcm),
                output_rail_samples=int(np.count_nonzero(np.abs(pcm) >= 1)),
                source_meta=meta)


def qualify(root):
    plan = json.loads((root / 'plan.json').read_text())
    seen, records, same_bank, outputs = set(), [], {}, {}
    for case in plan['cases']:
        for label in ('reference', 'candidate'):
            variant = case[label]
            key = (variant['role'], variant['workers'], case['rate'], case['block'],
                   case['notes'], case['callbacks'], case['pattern'])
            if key in seen:
                continue
            seen.add(key)
            binary = root / (variant['role'] + '-native')
            runs = []
            for repeat in range(2):
                with audio_workspace() as scratch:
                    rows, audio = scratch / 'rows.csv', scratch / 'audio.f32'
                    command = [str(binary), *arguments(case, variant, 'qualify', rows, audio)]
                    result = subprocess.run(command, env=dict(os.environ, MPC_PLUGIN_FOLDER=str(root / 'fixture')),
                                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=80)
                    if result.returncode:
                        write_json(root / 'native-qualification-failure.json',
                                   dict(command=command, returncode=result.returncode,
                                        stdout=result.stdout.decode(errors='replace'), stderr=result.stderr.decode(errors='replace')))
                        raise ValueError('Native probe qualification failed')
                    meta = json.loads(result.stdout)
                    record = analyze(meta, rows.read_bytes(), audio.read_bytes(), case, variant)
                    runs.append(record)
            if runs[0]['output_sha256'] != runs[1]['output_sha256']:
                raise ValueError('Untimed per-role output is not deterministic')
            outputs[key] = runs[0]['output_sha256']
            records.append(dict(case=case['id'], variant=variant, runs=runs))
            if case['id'] == 'control-same-bank-4n-128':
                same_bank[label] = runs[0]['output_sha256']
            write_json(root / 'native-qualification.json', dict(status='in_progress', records=records))
    if same_bank['reference'] != same_bank['candidate']:
        raise ValueError('Equal one-bank baseline/candidate sound changed')
    if plan.get('cross_policy_matching_banks_audio_exact'):
        for case in plan['cases']:
            hashes = []
            for label in ('reference', 'candidate'):
                variant = case[label]
                key = (variant['role'], variant['workers'], case['rate'], case['block'],
                       case['notes'], case['callbacks'], case['pattern'])
                hashes.append(outputs[key])
            if hashes[0] != hashes[1]:
                raise ValueError('Dispatch policy changed matching-bank native PCM: ' + case['id'])
    write_json(root / 'native-qualification.json', dict(status='PASS', records=records,
               one_bank_cross_role_audio_exact=True,
               all_matching_bank_policies_exact=bool(plan.get('cross_policy_matching_banks_audio_exact')),
               qualification_mode='untimed lockstep; no CPU/deadline claim'))


def summarize(root):
    """Keep unequal-capacity comparisons visibly separate from CPU-efficiency evidence."""
    plan = json.loads((root / 'plan.json').read_text())
    cases = []
    for case in plan['cases']:
        pairs = []
        for index, order in enumerate(paired_order(plan['pairs_per_case'])):
            members = {}
            for label in order:
                path = root / 'device' / (case['id'] + f'-p{index}-' + label + '.json')
                if not path.exists():
                    path = root / 'device-resume' / path.name
                if not path.exists():
                    break
                members[label] = json.loads(path.read_text())
            if len(members) != 2:
                break
            pair = dict(order=list(order))
            for label, record in members.items():
                pair[label] = dict(wall_seconds=record['worker_main_render_ns'] / 1e9,
                                   cpu_seconds=record['main_process_cpu_ns'] / 1e9,
                                   iterations=case['callbacks'] * case['block'],
                                   warmup_iterations=case['warmup'] * case['block'],
                                   evidence=record)
            pairs.append(pair)
        if pairs:
            cases.append(dict(id=case['id'], equal_resident_workload=case['equal_resident_workload'],
                              complete=len(pairs) == plan['pairs_per_case'],
                              paired=summarize_pairs(pairs)))
    write_json(root / 'paired-results.json', dict(cases=cases, expected_cases=len(plan['cases']),
               complete=len(cases) == len(plan['cases']) and all(case['complete'] for case in cases),
               cpu_metric='whole process; render metric is coordinator elapsed including helper completion',
               unequal_residency='expanded-capacity rows do not establish matched-audio speedup'))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('qualify', 'summarize'))
    parser.add_argument('root', type=Path)
    options = parser.parse_args()
    globals()[options.action](options.root.resolve())
