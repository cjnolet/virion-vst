"""Frozen 256-preset EDM recipe; compose DSP Lab captures and raw metrics."""
import argparse
import json
import os
from pathlib import Path
import subprocess

from dsp_lab.provenance import sha256, write_json
from dsp_lab.waveform import compare, read_wav, stats
from dsp_lab.workspace import audio_workspace, run_case

from bank import decode_single
from osc_filter_ablation import current_single
from reference_diagnostics import check_recorded_reference_log

ROOT = Path(__file__).resolve().parents[1]
PRIVATE = ROOT / 'private/edm-parity-256'


def prepare():
    base = ROOT.parent
    refdir = base / 'virion-ostirus-edm-100/private/ostirus-edm-100/reference-full'
    manifest = refdir / 'reference-manifest.json'
    ref = json.loads(manifest.read_text())
    canonical = refdir.parent / 'canonical'
    bank = Path.home() / 'Documents/New project 2/virion-mpc/private/edm'
    content = base / 'virion-ostirus-edm-100/mpc/Virion/Content'
    expected = json.loads((base / 'virion-acid-moog-fixes/private/acid-moog/mpc-content.json').read_text())
    resources = {k: str(content / k) for k in expected
                 if '/' not in k and k not in ('README.txt', 'SDK-LICENSE.txt')}
    resources['ti2-filter.tables'] = str(base / 'virion-acid-moog-fixes/private/acid-moog/ti2-filter-v4.tables')
    for name, path in resources.items():
        assert sha256(Path(path)) == expected[name], name
    assert ref['calibration']['passed'] and len(ref['patches']) == 256
    assert sha256(refdir / 'edm-probe.tsv') == ref['events_sha256']
    assert all(ref['calibration'][key] == ref[key]
               for key in ('firmware_sha256', 'reference_binary_sha256'))
    for row in ref['calibration']['checks']:
        if 'reference_log' in row:
            check_recorded_reference_log(refdir / 'calibration' / f"sine-{row['rate']}.log", row['reference_log'])
    for name in ('tasks', 'measurements', 'investigators'):
        (PRIVATE / name).mkdir(parents=True, exist_ok=True)
    rows = []
    for number, row in enumerate(sorted(ref['patches'], key=lambda p: p['id']), 1):
        identity = row['id']
        source, can = bank / row['reference_sysex'], canonical / f'{identity}.syx'
        state, wav = refdir / f'{identity}-state.syx', refdir / row['wav']
        assert sha256(source) == row['edit_buffer_sha256']
        assert sha256(can) == row['expected_version12_sha256']
        assert sha256(wav) == row['wav_sha256'] and sha256(state) == row['state_sha256']
        assert current_single(state.read_bytes(), row['name']) == can.read_bytes()
        check_recorded_reference_log(refdir / f'{identity}.log', row['reference_log'])
        name, raw = decode_single(can.read_bytes())
        assert name == row['name']
        task = dict(number=number, id=identity, name=name, source=str(source),
                    source_sha256=sha256(source), canonical=str(can), canonical_sha256=sha256(can),
                    raw_version12=list(raw), reference_audio=str(wav), reference_audio_sha256=sha256(wav),
                    reference_diagnostics=row['reference_log'], oscillator_models=row['oscillator_models'],
                    unison_raw=row['unison_raw'], arp_mode_raw=row['arp_mode_raw'],
                    measurement=str(PRIVATE / 'measurements' / f'{identity}.json'),
                    own_directory=str(PRIVATE / 'investigators' / f'{number:03d}'),
                    historical_acid_bank=str(base / 'virion-acid-moog-fixes/private/acid-moog/combined-final-bank.json'))
        write_json(PRIVATE / 'tasks' / f'{number:03d}.json', task)
        rows.append({key: task[key] for key in ('number', 'id', 'name')})
    config = dict(baseline_commit=subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip(),
                  reference_manifest=str(manifest), reference_manifest_sha256=sha256(manifest),
                  reference_directory=str(refdir), bank=str(bank), canonical_directory=str(canonical),
                  events=str(refdir / 'edm-probe.tsv'), events_sha256=ref['events_sha256'],
                  geometry={key: ref[key] for key in ('rate', 'frames', 'block')},
                  resources=resources, resource_sha256={k: sha256(Path(p)) for k, p in resources.items()},
                  renderer=str(ROOT / 'build/render-sequence'), preset_tasks=rows,
                  reference_verified=dict(all256_audio_hashes=True, all256_source_hashes=True,
                                          all256_live_version12_readbacks=True, all256_two_mmu_zero_fault_logs=True,
                                          rate_calibrations=True),
                  reference_scope='Stock calibrated OsTIrus software; not physical TI2 or complete allocation parity.')
    write_json(PRIVATE / 'campaign.json', config)
    print('Verified and prepared 256 EDM preset tasks', flush=True)


def measure(start, stop, renderer, label, section_gain=None, *, campaign=None, task_directory=None, output_directory=None):
    config = json.loads((campaign or PRIVATE / 'campaign.json').read_text())
    tasks = task_directory or PRIVATE / 'tasks'
    resources = config['resources']
    assert all(sha256(Path(path)) == config['resource_sha256'][name] for name, path in resources.items())
    assert sha256(Path(config['events'])) == config['events_sha256']
    resource_args = [resources[k] for k in ('ti2-arpeggiator.patterns', 'ti-wavetables.vwt', 'classic-waveforms.vcw')]
    resource_args += ['0']
    for flag, file in [('effects', 'ti2-effect-presets.tables'), ('envelopes', 'ti2-envelope.tables'),
                       ('filters', 'ti2-filter.tables'), ('waves', 'ti2-waves.t2w'),
                       ('oscillators', 'ti2-oscillators.tables')]:
        resource_args += ['--ti2-' + flag, resources[file]]
    resource_args += ['--ti2-classic-keyfollow', '1']
    if section_gain is not None:
        resource_args += ['--ti2-section-gain', str(section_gain)]
    dest = output_directory or PRIVATE / ('measurements' if label == 'baseline' else label)
    dest.mkdir(parents=True,exist_ok=True)
    binary_hash = sha256(renderer)
    for row in config['preset_tasks'][start - 1:stop]:
        task = json.loads((tasks / f"{row['number']:03d}.json").read_text())
        record = dict(number=row['number'], id=row['id'], name=row['name'], label=label,
                      source_commit=config['baseline_commit'], native_binary_sha256=binary_hash,
                      source_sha256=task['source_sha256'], reference_audio_sha256=task['reference_audio_sha256'],
                      resource_sha256=config['resource_sha256'], geometry=config['geometry'],
                      normalization='none', offset_frames=0)
        record['section_gain_override'] = section_gain
        native_provenance = Path(str(renderer) + '.json')
        if native_provenance.is_file():
            record['native_source_provenance_sha256'] = sha256(native_provenance)
            record['native_source_provenance_path'] = str(native_provenance)
            record['source_commit_is_base_only'] = True
        with audio_workspace() as work:
            try:
                output, log = work / 'native.wav', work / 'native.log'
                assert sha256(Path(task['source'])) == task['source_sha256']
                assert sha256(Path(task['reference_audio'])) == task['reference_audio_sha256']
                if task.get('canonical'):
                    canonical = Path(task['canonical'])
                    assert sha256(canonical) == task['canonical_sha256']
                    _, raw = decode_single(canonical.read_bytes())
                    assert list(raw) == task['raw_version12']
                if task.get('reference_diagnostics'):
                    check_recorded_reference_log(Path(config['reference_directory'])/(row['id']+'.log'),task['reference_diagnostics'])
                geometry = config['geometry']
                # CLI's loaded factory tempo becomes the explicit host tempo;
                # the old reference also ran each preset's factory clock.
                tempo = 63 + task['raw_version12'][144]
                command = [str(renderer), str(output), task['source'], config['events'],
                           str(geometry['rate']), str(geometry['frames']), str(geometry['block']),
                           *resource_args, '--tempo', str(tempo)]
                record['command'] = command
                record['host_bpm'] = tempo
                with log.open('w') as stream:
                    run_case(command, stdout=stream, stderr=subprocess.STDOUT, timeout=120, check=True)
                record['native_log'] = log.read_text().splitlines()
                rate, reference = read_wav(Path(task['reference_audio']))
                other_rate, native = read_wav(output)
                assert rate == other_rate == geometry['rate']
                assert len(reference) == len(native) == geometry['frames']
                record['native_audio_sha256'] = sha256(output)
                record['reference_stats'], record['native_stats'] = stats(reference), stats(native)
                record['regions'] = {name: compare(reference[a:b], native[a:b], rate, 0)
                                     for name, a, b in [('full', 0, geometry['frames']),
                                                       ('attack', 24000, 48000), ('held', 48000, 168000),
                                                       ('release', 168000, geometry['frames'])]}
                record['valid'] = True
            except (AssertionError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
                record['valid'] = False
                record['error'] = str(error)
                record['last_log'] = log.read_text().splitlines()[-20:] if log.exists() else []
        record['scratch_removed'] = not work.exists()
        write_json(dest / f"{row['id']}.json", record)
        print(row['number'], row['id'], row['name'], record['valid'], flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('operation', choices=['prepare', 'measure'])
    parser.add_argument('--start', type=int, default=1)
    parser.add_argument('--stop', type=int, default=256)
    parser.add_argument('--renderer', type=Path, default=ROOT / 'build/render-sequence')
    parser.add_argument('--label', default='baseline')
    parser.add_argument('--section-gain', type=int, choices=[0, 1])
    args = parser.parse_args()
    if args.operation == 'prepare':
        prepare()
    else:
        if not 1 <= args.start <= args.stop <= 256:
            parser.error('EDM preset range must be within 1..256')
        if not args.label.replace('-', '').replace('_', '').isalnum():
            parser.error('Use a simple owned result label')
        measure(args.start, args.stop, args.renderer.resolve(), args.label, args.section_gain)
