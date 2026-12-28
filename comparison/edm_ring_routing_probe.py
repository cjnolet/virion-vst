"""Authored Ring/oscillator-volume controls across TI2 filter admission paths."""
import json
import os
from pathlib import Path
import subprocess

from dsp_lab.provenance import sha256, write_json
from dsp_lab.waveform import read_wav, stats, compare
from dsp_lab.workspace import audio_workspace, run_case
from bank import decode_single
from calibrate_reference import sine_patch
from osc_filter_ablation import encode, current_single
from reference_diagnostics import check_reference_log

ROOT = Path(__file__).resolve().parents[1]
PRIVATE = ROOT / 'private/edm-parity-256'
PROJECT = Path.home() / 'Documents/New project 2/virion-mpc/private'


def main():
    config = json.loads((PRIVATE / 'campaign.json').read_text())
    reference = PROJECT / 'osc-filter-parity-20261219/reference'
    firmware = PROJECT / 'ostirus/Access Virus TI.bin'
    oldref = json.loads(Path(config['reference_manifest']).read_text())
    assert sha256(reference) == oldref['reference_binary_sha256']
    assert sha256(firmware) == oldref['firmware_sha256']
    renderer = Path(os.environ.get('VIRION_RING_NATIVE', config['renderer'])).resolve()
    native_only = os.environ.get('VIRION_RING_NATIVE_ONLY') == '1'
    volume_study = os.environ.get('VIRION_RING_OSCVOL_STUDY') == '1'
    reference_file = 'ring-oscvol-study.json' if volume_study else 'ring-routing-all-selectors.json'
    reference_rows = {}
    if native_only:
        reference_rows = {row['label']: row for row in json.loads((PRIVATE / reference_file).read_text())['rows']}
    template = sine_patch()
    name, raw = decode_single(template)
    raw = bytearray(raw)
    raw[0], raw[25], raw[26], raw[33] = 12, 71, 64, 64
    raw[36], raw[50] = 0, 127
    resources = config['resources']
    flags = [resources[k] for k in ('ti2-arpeggiator.patterns', 'ti-wavetables.vwt', 'classic-waveforms.vcw')] + ['0']
    for flag, key in [('effects', 'ti2-effect-presets.tables'), ('envelopes', 'ti2-envelope.tables'),
                      ('filters', 'ti2-filter.tables'), ('waves', 'ti2-waves.t2w'),
                      ('oscillators', 'ti2-oscillators.tables')]:
        flags += ['--ti2-' + flag, resources[key]]
    flags += ['--ti2-classic-keyfollow', '1', '--tempo', '120']
    section_gain = os.environ.get('VIRION_SECTION_GAIN')
    if section_gain is not None:
        assert section_gain in ('0', '1')
        flags += ['--ti2-section-gain', section_gain]
    cases = [(f'route{r}-sat{s}', {53: r, 49: s}) for r in (0, 2, 3) for s in (0, 4, 7, 13)]
    cases += [(f'ringOff-sat{s}', {53: 0, 49: s, 50: 0}) for s in (0, 4, 7, 13)]
    cases += [(f'oscVol64-sat{s}', {53: 0, 49: s, 36: 64}) for s in (0, 4, 7, 13)]
    if os.environ.get('VIRION_RING_ALL_SELECTORS') == '1':
        cases = [(f'route{r}-sat{s}', {53: r, 49: s}) for r in (0, 2, 3) for s in range(17)]
        cases += [(f'ringOff-sat{s}', {53: 0, 49: s, 50: 0}) for s in range(17)]
        cases += [(f'oscVol64-sat{s}', {53: 0, 49: s, 36: 64}) for s in range(17)]
    if volume_study:
        cases = [(f'vol{v}-sat{s}-ring{r}', {53: 0, 49: s, 36: v, 50: r})
                 for v in (16, 32, 48, 64, 80, 96, 127)
                 for s in (0, 4, 7, 10, 13) for r in (0, 127)]
    result = dict(scope='Authored two-sine Ring, OscillatorVolume0 vs64, filters and saturation controls; not factory-preset equivalence.',
                  reference_sha256=sha256(reference), firmware_sha256=sha256(firmware),
                  native_sha256=sha256(renderer), reference_reexecuted=not native_only,
                  section_gain_override=section_gain, rows=[])
    if native_only:
        result['reference_scalar_manifest_sha256'] = sha256(PRIVATE / reference_file)
    for label, edits in cases:
        row = dict(label=label, edits=edits)
        with audio_workspace() as work:
            try:
                intended = bytes(edits.get(i, v) for i, v in enumerate(raw))
                patch, events, state = work / 'patch.syx', work / 'events.tsv', work / 'state.syx'
                patch.write_bytes(encode(intended, template))
                events.write_text('0 wheel 0 0\n0 pressure 0 0\n0 sustain 0 0\n0 bend 0 0\n24576 note_on 69 100\n98304 note_off 69 0\n')
                row['patch_sha256'], row['events_sha256'] = sha256(patch), sha256(events)
                if native_only:
                    original = reference_rows[label]
                    assert row['patch_sha256'] == original['patch_sha256']
                    assert row['events_sha256'] == original['events_sha256']
                    row['original'], row['diagnostics'] = original['original'], original['diagnostics']
                audio = {}
                commands = [('original', [str(reference), 'render', str(firmware), str(patch), str(events),
                                                    '48000', '144000', '256', str(work / 'original.wav'), str(state)]),
                            ('native', [str(renderer), str(work / 'native.wav'), str(patch), str(events),
                                        '48000', '144000', '256', *flags])]
                for side, command in commands:
                    if native_only and side == 'original':
                        continue
                    log = work / f'{side}.log'
                    with log.open('w') as stream:
                        run_case(command, stdout=stream, stderr=subprocess.STDOUT, timeout=120, check=True)
                    if side == 'original':
                        row['diagnostics'] = check_reference_log(log, require_mmu=True)
                        _, got = decode_single(current_single(state.read_bytes(), name))
                        row['readback_differences'] = {i: [a, b] for i, (a, b) in enumerate(zip(intended, got)) if a != b}
                        assert got == intended, row['readback_differences']
                    rate, audio[side] = read_wav(work / f'{side}.wav')
                    assert rate == 48000 and len(audio[side]) == 144000
                    row[side] = dict(audio_sha256=sha256(work / f'{side}.wav'),
                                     held=stats(audio[side][49152:94208]), full=stats(audio[side]))
                if not native_only:
                    row['raw_held_comparison'] = compare(audio['original'][49152:94208], audio['native'][49152:94208], 48000, 0)
                else:
                    row['raw_held_comparison'] = None
                    row['comparison_scope'] = 'Candidate routing levels/nulls against hashed prior original scalars; no new waveform comparison.'
                row['valid'] = True
            except (AssertionError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
                row['valid'], row['error'] = False, str(error)
                row['last_logs'] = {p.name: p.read_text().splitlines()[-12:] for p in work.glob('*.log')}
        row['scratch_removed'] = not work.exists()
        result['rows'].append(row)
        filename = 'ring-routing-all-selectors.json' if os.environ.get('VIRION_RING_ALL_SELECTORS') == '1' else 'ring-routing-probe.json'
        if volume_study:
            filename = 'ring-oscvol-study.json'
        if native_only:
            tag = os.environ.get('VIRION_RING_LABEL', 'candidate')
            assert tag.replace('-', '').isalnum()
            filename = f'ring-oscvol-native-{tag}.json' if volume_study else f'ring-routing-native-{tag}.json'
        write_json(PRIVATE / filename, result)
        print(label, row['valid'], {s: row[s]['held']['rms_dbfs'] for s in ('original', 'native')}
              if row['valid'] else row.get('error'), flush=True)
        if not row['valid']:
            return 1
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
