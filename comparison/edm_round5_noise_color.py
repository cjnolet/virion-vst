"""Virion-specific Noise Color/F1 causal recipe; shared capture/metrics are DSP Lab."""
import argparse
import itertools
import json
import subprocess
from pathlib import Path

import numpy as np
from dsp_lab.provenance import sha256, write_json
from dsp_lab.spectral import band_power_dbfs
from dsp_lab.waveform import compare, read_wav, stats
from dsp_lab.workspace import audio_workspace, run_case

from bank import decode_single
from calibrate_reference import calibrate, sine_patch
from osc_filter_ablation import OVERRIDES, current_single, encode
from reference_diagnostics import check_reference_log
from source_isolation import FIXED

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'private/edm-parity-round5-root'
BANDS = [(20, 100), (100, 500), (500, 2000), (2000, 5000),
         (5000, 10000), (10000, 18000), (18000, 22000)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--native', type=Path)
    parser.add_argument('--native-sha256')
    parser.add_argument('--output', default='noise-color-cutoff-controls.json')
    parser.add_argument('--colors', type=int, nargs='+', default=[0,32,64,79,96,127], choices=range(128))
    parser.add_argument('--cutoffs', type=int, nargs='+', default=[64,96,127], choices=range(128))
    parser.add_argument('--pans', type=int, nargs='+', default=[64], choices=range(128))
    parser.add_argument('--source', choices=['noise','classic'], default='noise')
    parser.add_argument('--fm-noise-probe', action='store_true')
    parser.add_argument('--fm-source', type=int, choices=range(4), default=3)
    parser.add_argument('--noise-volume', type=int, choices=range(128), default=127)
    args = parser.parse_args()
    config = json.loads((OUT / 'campaign.json').read_text())
    previous = json.loads(Path(config['reference_manifest']).read_text())
    private = Path.home() / 'Documents/New project 2/virion-mpc/private'
    reference = private / 'osc-filter-parity-20261219/reference'
    firmware = private / 'ostirus/Access Virus TI.bin'
    assert sha256(reference) == previous['reference_binary_sha256']
    assert sha256(firmware) == previous['firmware_sha256']
    resources = config['resources']
    assert all(sha256(Path(p)) == config['resource_sha256'][k] for k, p in resources.items())
    native = args.native or ROOT / 'build/render-sequence'
    expected_native = args.native_sha256 if args.native else json.loads((OUT / 'baseline-renderer.json').read_text())['binary_sha256']
    assert expected_native and sha256(native) == expected_native
    flags = [resources[k] for k in ('ti2-arpeggiator.patterns', 'ti-wavetables.vwt', 'classic-waveforms.vcw')] + ['0']
    for option, key in [('effects', 'ti2-effect-presets.tables'), ('envelopes', 'ti2-envelope.tables'),
                        ('filters', 'ti2-filter.tables'), ('waves', 'ti2-waves.t2w'),
                        ('oscillators', 'ti2-oscillators.tables')]:
        flags += ['--ti2-' + option, resources[key]]
    flags += ['--ti2-classic-keyfollow', '1', '--tempo', '120']
    template = sine_patch()
    name, raw = decode_single(template)
    raw = bytearray(raw)
    for i, v in {**OVERRIDES, **FIXED, 0: 12, 36: 0, 37: 127, 39: 64, 91: 100}.items():
        raw[i] = v
    if args.source == 'classic':
        raw[36], raw[37] = 64, 0
    if args.fm_noise_probe:
        raw[36],raw[37],raw[33],raw[27],raw[162]=64,args.noise_volume,127,64,args.fm_source
    frames, held, release = 240000, (48000, 168000), (196608, 240000)
    events_text = ('0 wheel 0 0\n0 pressure 0 0\n0 sustain 0 0\n0 bend 0 0\n'
                   '24576 note_on 69 100\n196608 note_off 69 0\n')
    assert Path(args.output).name == args.output
    output = OUT / args.output
    assert not output.exists(), 'Keep previous attempts; use a fresh declared result'
    report = dict(scope=('Authored static FM consumer diagnostic; original calibrated software, not physical TI2' if args.fm_noise_probe else
                         'Authored practical source endpoint; original calibrated software, not physical bypass/TI2'),
                  baseline_commit='1a1874caf9558e8bc5010ea0e723f067ea565e2b',
                  isolated_candidate=bool(args.native),
                  source=args.source, declared_colors=args.colors, declared_cutoffs=args.cutoffs, declared_pans=args.pans,
                  fm_probe=args.fm_noise_probe,fm_source=args.fm_source if args.fm_noise_probe else None,
                  fm_probe_noise_volume=args.noise_volume if args.fm_noise_probe else None,
                  script_sha256=sha256(Path(__file__)), protocol_sha256=sha256(OUT / 'PROTOCOL.md'),
                  reference_sha256=sha256(reference), firmware_sha256=sha256(firmware),
                  native_sha256=sha256(native), resource_sha256=config['resource_sha256'],
                  sample_rate=48000, block=256, frames=frames, held_window=list(held),
                  release_window=list(release), events=events_text, bands_hz=BANDS,
                  normalization='none', offset_frames=0, rows=[])
    with audio_workspace() as work:
        report['calibration'] = calibrate(reference, firmware, work / 'calibration', require_mmu=True)
    report['calibration_scratch_removed'] = not work.exists()
    write_json(output, report)
    for color in args.colors:
        for cutoff,pan in itertools.product(args.cutoffs,args.pans):
            intended = bytearray(raw)
            intended[39], intended[40], intended[10] = color, cutoff, pan
            row = dict(color_raw=color, f1_cutoff_raw=cutoff, pan_raw=pan)
            with audio_workspace() as work:
                try:
                    patch, events, state = work / 'patch.syx', work / 'events.tsv', work / 'state.syx'
                    patch.write_bytes(encode(intended, template))
                    events.write_text(events_text)
                    row.update(patch_sha256=sha256(patch), events_sha256=sha256(events))
                    refwav, log = work / 'original.wav', work / 'reference.log'
                    with log.open('w') as stream:
                        run_case([reference, 'render', firmware, patch, events, '48000', str(frames), '256', refwav, state],
                                 stdout=stream, stderr=subprocess.STDOUT, timeout=180, check=True)
                    row['diagnostics'] = check_reference_log(log, require_mmu=True)
                    _, actual = decode_single(current_single(state.read_bytes(), name))
                    row['readback_differences'] = {i: [a, b] for i, (a, b) in enumerate(zip(intended, actual)) if a != b}
                    assert bytes(intended) == actual, row['readback_differences']
                    wav = work / 'native.wav'
                    with (work / 'native.log').open('w') as stream:
                        run_case([native, wav, patch, events, '48000', str(frames), '256', *flags],
                                 stdout=stream, stderr=subprocess.STDOUT, timeout=180, check=True)
                    rr, original = read_wav(refwav)
                    nr, other = read_wav(wav)
                    assert rr == nr == 48000 and len(original) == len(other) == frames
                    for label, audio, path in [('original', original, refwav), ('native', other, wav)]:
                        bands = band_power_dbfs(audio[held[0]:held[1]], 48000, BANDS, nfft=4096, hop=1024)
                        power = bands['power'].mean(axis=0)
                        row[label] = dict(audio_sha256=sha256(path), full=stats(audio),
                                          held=stats(audio[held[0]:held[1]]), release=stats(audio[release[0]:release[1]]),
                                          band_power_per_channel=power.tolist(),
                                          band_dbfs_per_channel=(10*np.log10(np.maximum(power, 1e-30))).tolist(),
                                          band_zero_per_channel=(power == 0).tolist(), spectral_metadata=bands['metadata'])
                    row['comparisons'] = {label: compare(original[a:b], other[a:b], 48000, 0)
                                          for label, (a, b) in [('full', (0, frames)), ('held', held), ('release', release)]}
                    row['valid'] = True
                except (AssertionError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
                    row.update(valid=False, error=str(error), logs={p.name: p.read_text().splitlines() for p in work.glob('*.log')})
            row['scratch_removed'] = not work.exists()
            report['rows'].append(row)
            write_json(output, report)
            print(color, cutoff, row['valid'], row.get('error', ''), flush=True)
            if not row['valid']:
                raise SystemExit(1)


if __name__ == '__main__':
    main()
