"""Authored single-tone controls for TI2 EQ units; no fitted audio comparison."""
import json
import os
from pathlib import Path
import subprocess

import numpy as np
from dsp_lab.provenance import sha256, write_json
from dsp_lab.waveform import read_wav, stats, compare
from dsp_lab.workspace import audio_workspace, run_case

from bank import decode_single
from calibrate_reference import sine_patch, frequency
from osc_filter_ablation import encode, current_single
from reference_diagnostics import check_reference_log

ROOT = Path(__file__).resolve().parents[1]
PRIVATE = ROOT / 'private/edm-parity-256'
REFERENCE = Path.home() / 'Documents/New project 2/virion-mpc/private/osc-filter-parity-20261219/reference'
FIRMWARE = Path.home() / 'Documents/New project 2/virion-mpc/private/ostirus/Access Virus TI.bin'
RATE, BLOCK = int(os.environ.get('VIRION_EQ_RATE', '48000')), 256
NOTES = [36, 48, 60, 69, 76, 84, 91, 96, 103, 108, 115, 120]
FREQUENCY_CHARACTERIZE = os.environ.get('VIRION_EQ_FREQUENCY_CHARACTERIZE') == '1'
PERIOD = 65536 if FREQUENCY_CHARACTERIZE else 24576
GATE = 49152 if FREQUENCY_CHARACTERIZE else 16384
RMS_BEGIN = 16384 if FREQUENCY_CHARACTERIZE else 8192
RMS_END = 48640 if FREQUENCY_CHARACTERIZE else 15872
FRAMES = 8192 + len(NOTES) * PERIOD


def main():
    config = json.loads((PRIVATE / 'campaign.json').read_text())
    oldref = json.loads(Path(config['reference_manifest']).read_text())
    assert sha256(REFERENCE) == oldref['reference_binary_sha256']
    assert sha256(FIRMWARE) == oldref['firmware_sha256']
    template = sine_patch()
    name, raw = decode_single(template)
    raw = bytearray(raw)
    raw[0] = 12
    raw[220] = raw[223] = raw[224] = 64
    raw[221], raw[222] = 84, 64
    cases = [('flat', {})]
    cases += [(f'high-{v}', {174: v, 224: 96}) for v in (0, 32, 64, 96, 126, 127)]
    cases += [(f'mid-{v}', {221: v, 220: 96}) for v in (0, 32, 64, 84, 96, 127)]
    cases += [(f'q-{v}', {222: v, 220: 96}) for v in (0, 32, 64, 96, 127)]
    if os.environ.get('VIRION_EQ_GAIN_CONTROLS') == '1':
        cases = [('flat', {})] + [(f'mid-gain-{v}', {221: 84, 222: 64, 220: v})
                                  for v in (32, 48, 80, 96, 112, 127)]
    if os.environ.get('VIRION_EQ_Q_CHARACTERIZE') == '1':
        cases = [('flat', {})] + [(f'q-{v}', {221: 84, 222: v, 220: 80}) for v in range(128)]
    if os.environ.get('VIRION_EQ_VALIDATE') == '1':
        cases = [('flat', {})] + [(f'q{q}-g{g}-f{f}', {221: f, 222: q, 220: g})
                                  for q in (0, 32, 51, 64, 96, 127)
                                  for g in (32, 48, 96, 112) for f in (64, 84, 96)]
    if FREQUENCY_CHARACTERIZE:
        cases = [('flat', {})] + [(f'frequency-{v}', {221: v, 222: 64, 220: 80})
                                  for v in (32, 48, 56, 64, 72, 80, 84, 96, 108)]
    if os.environ.get('VIRION_EQ_VALIDATE_V2') == '1':
        cases = [('flat', {})] + [(f'q{q}-g{g}-f{f}', {221: f, 222: q, 220: g})
                                  for q in (8, 44, 79, 118)
                                  for g in (40, 88, 104) for f in (56, 76, 92, 104)]
        cases += [(f'boundary-q64-g{g}-f{f}', {221: f, 222: 64, 220: g})
                  for g in (32, 96) for f in (0, 127)]
    if os.environ.get('VIRION_EQ_SHELF_TRAIN') == '1':
        cases = [('flat', {})]
        cases += [(f'high-f{f}-g80', {174: f, 224: 80})
                  for f in (0, 16, 32, 48, 64, 80, 96, 112, 120, 124, 127)]
        cases += [(f'low-f{f}-g80', {173: f, 223: 80})
                  for f in (0, 16, 32, 48, 64, 80, 96, 112, 127)]
    if os.environ.get('VIRION_EQ_SHELF_VALIDATE') == '1' or os.environ.get('VIRION_EQ_SHELF_RECHECK_V4') == '1':
        cases = [('flat', {})]
        cases += [(f'high-f{f}-g{g}', {174: f, 224: g})
                  for f in (8, 24, 40, 56, 72, 88, 104, 116, 122, 125, 126)
                  for g in (32, 88, 112, 127)]
        cases += [(f'low-f{f}-g{g}', {173: f, 223: g})
                  for f in (8, 24, 40, 56, 72, 88, 104, 120, 126)
                  for g in (32, 88, 112, 127)]
    if os.environ.get('VIRION_EQ_SHELF_HEADROOM') == '1':
        cases = []
        for volume in (64,48,32,16):
            cases.append((f'flat-v{volume}', {36:volume}))
            cases += [(f'{band}-g{gain}-v{volume}', {36:volume,frequency:raw_frequency,gain_control:gain})
                      for band,frequency,raw_frequency,gain_control in (('low',173,126,223),('high',174,8,224))
                      for gain in (112,127)]
    if os.environ.get('VIRION_EQ_SHELF_VALIDATE_V4') == '1':
        cases = [('flat', {})]
        cases += [(f'{band}-f{f}-g{g}', {frequency:f,gain_control:g})
                  for band,frequency,gain_control,frequencies in
                  (('high',174,224,(10,42,74,98)), ('low',173,223,(10,42,74,106)))
                  for f in frequencies for g in (40,72,104)]
        cases += [(f'boundary-high-f{f}-g{g}', {174:f,224:g})
                  for f in (0,112,127) for g in (0,48,96)]
    resources = config['resources']
    args = [resources[k] for k in ('ti2-arpeggiator.patterns', 'ti-wavetables.vwt', 'classic-waveforms.vcw')] + ['0']
    for flag, key in [('effects', 'ti2-effect-presets.tables'), ('envelopes', 'ti2-envelope.tables'),
                      ('filters', 'ti2-filter.tables'), ('waves', 'ti2-waves.t2w'),
                      ('oscillators', 'ti2-oscillators.tables')]:
        if RATE != 48000 and flag == 'oscillators':
            continue  # The raw oscillator adapter is deliberately48k-only.
        args += ['--ti2-' + flag, resources[key]]
    args += ['--ti2-classic-keyfollow', '1', '--tempo', '120']
    events_text = '0 wheel 0 0\n0 pressure 0 0\n0 bend 0 0\n0 sustain 0 0\n'
    for i, note in enumerate(NOTES):
        onset = 8192 + i * PERIOD
        events_text += f'{onset} note_on {note} 100\n{onset + GATE} note_off {note} 0\n'
    renderer = Path(os.environ.get('VIRION_EQ_NATIVE', config['renderer'])).resolve()
    result = dict(reference_sha256=sha256(REFERENCE), firmware_sha256=sha256(FIRMWARE),
                  native_sha256=sha256(renderer), resource_sha256=config['resource_sha256'],
                  native_resource_args=args, native_raw_oscillator_resource_enabled=RATE == 48000,
                  notes=NOTES, rate=RATE, frames=FRAMES, block=BLOCK, events=events_text,
                  period_frames=PERIOD, gate_frames=GATE, rms_window=[RMS_BEGIN, RMS_END],
                  scope='Authored basic single-tone sequential notes, one at a time; EQ on/off response diagnostics. Raw unfitted levels and comparisons retained.', rows=[])
    for label, edits in cases:
        row = dict(label=label, edits=edits)
        with audio_workspace() as work:
            try:
                intended = bytes(edits.get(i, value) for i, value in enumerate(raw))
                patch, events, state = work / 'probe.syx', work / 'events.tsv', work / 'state.syx'
                patch.write_bytes(encode(intended, template))
                events.write_text(events_text)
                row['patch_sha256'], row['events_sha256'] = sha256(patch), sha256(events)
                outputs = {}
                for side, command in [('original', [str(REFERENCE), 'render', str(FIRMWARE), str(patch),
                                                    str(events), str(RATE), str(FRAMES), str(BLOCK),
                                                    str(work / 'original.wav'), str(state)]),
                                      ('native', [str(renderer), str(work / 'native.wav'), str(patch),
                                                  str(events), str(RATE), str(FRAMES), str(BLOCK), *args])]:
                    log = work / f'{side}.log'
                    with log.open('w') as stream:
                        run_case(command, stdout=stream, stderr=subprocess.STDOUT, timeout=120, check=True)
                    if side == 'original':
                        row['diagnostics'] = check_reference_log(log, require_mmu=True)
                        _, readback = decode_single(current_single(state.read_bytes(), name))
                        row['readback_differences'] = {i: [a, b] for i, (a, b) in enumerate(zip(intended, readback)) if a != b}
                        assert readback == intended, row['readback_differences']
                    rate, audio = read_wav(work / f'{side}.wav')
                    assert rate == RATE and len(audio) == FRAMES
                    outputs[side] = audio
                    row[side] = dict(audio_sha256=sha256(work / f'{side}.wav'), stats=stats(audio),
                                     rms_by_note=[np.sqrt(np.mean(audio[8192 + i * PERIOD + RMS_BEGIN:8192 + i * PERIOD + RMS_END] ** 2, axis=0)).tolist()
                                                  for i in range(len(NOTES))])
                    if FREQUENCY_CHARACTERIZE and label == 'flat':
                        row[side]['measured_frequency_hz'] = [frequency(audio[8192 + i * PERIOD + RMS_BEGIN:8192 + i * PERIOD + RMS_END, 0], RATE)
                                                               for i in range(len(NOTES))]
                row['raw_comparison'] = compare(outputs['original'], outputs['native'], RATE, 0)
                row['valid'] = True
            except (AssertionError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
                row['valid'] = False
                row['error'] = str(error)
                row['last_logs'] = {p.name: p.read_text().splitlines()[-12:] for p in work.glob('*.log')}
        row['scratch_removed'] = not work.exists()
        result['rows'].append(row)
        filename = 'eq-gain-controls.json' if os.environ.get('VIRION_EQ_GAIN_CONTROLS') == '1' else 'eq-controls-probe.json'
        if os.environ.get('VIRION_EQ_Q_CHARACTERIZE') == '1':
            filename = 'eq-q-characterization.json'
        if os.environ.get('VIRION_EQ_VALIDATE') == '1':
            filename = f'eq-heldout-{RATE}.json'
        if FREQUENCY_CHARACTERIZE:
            filename = f'eq-frequency-characterization-{RATE}.json'
        if os.environ.get('VIRION_EQ_VALIDATE_V2') == '1':
            filename = f'eq-heldout-v2-{RATE}.json'
        if os.environ.get('VIRION_EQ_SHELF_TRAIN') == '1':
            filename = f'eq-shelf-training-{RATE}.json'
        if os.environ.get('VIRION_EQ_SHELF_VALIDATE') == '1':
            filename = f'eq-shelf-heldout-{RATE}.json'
        if os.environ.get('VIRION_EQ_SHELF_HEADROOM') == '1':
            filename = f'eq-shelf-headroom-{RATE}.json'
        if os.environ.get('VIRION_EQ_SHELF_VALIDATE_V4') == '1':
            filename = f'eq-shelf-heldout-v4-{RATE}.json'
        if os.environ.get('VIRION_EQ_SHELF_RECHECK_V4') == '1':
            filename = f'eq-shelf-regression-v4-{RATE}.json'
        write_json(PRIVATE / filename, result)
        print(label, row['valid'], row.get('error', ''), flush=True)
        if not row['valid']:
            return 1
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
