#!/usr/bin/env python3
"""Fixed HyperLd QR MPC recipe, using maintained SDK transport and DSP Lab tools.

No installation, application/transport control, audio-device opening or system
configuration. This file owns Virion's fixture, workload and acceptance policy.
"""
import argparse
import gzip
import io
import json
import os
from pathlib import Path, PurePosixPath
import re
import runpy
import shlex
import tarfile
import time

from dsp_lab.benchmark import paired_order
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace
from poly_glide_deadlines import analyze, arguments, summarize


def main(root, sdk, device, resume_deferred=False):
    plan = json.loads((root / 'plan.json').read_text())
    release = json.loads((root / ('device-resume-release.json' if resume_deferred else 'device-release.json')).read_text())
    expiry = release['expires_unix']
    duration = 180 if resume_deferred else plan['device_window_max_seconds']
    if (expiry <= time.time() or expiry - release['start_unix'] != duration
            or not 0 < plan['device_window_max_seconds'] <= 600):
        raise ValueError('The explicit bounded coordinated window is not current')
    if json.loads((root / 'native-qualification.json').read_text())['status'] != 'PASS':
        raise ValueError('Native admission is incomplete')
    target = root / ('device-resume' if resume_deferred else 'device')
    if (target / 'receipt.json').exists():
        raise ValueError('One-shot cohort already attempted; preserve its results')
    artifacts = json.loads((root / 'arm-artifacts.json').read_text())
    if resume_deferred:
        initial_path = root / 'initial-receipt.json'
        initial = json.loads(initial_path.read_text())
        planned = [(case, label, case['id'] + f'-p{pair}-' + label)
                   for case in plan['cases']
                   for pair, order in enumerate(paired_order(plan['pairs_per_case']))
                   for label in order]
        if (not initial['cleanup_verified'] or initial.get('error') !=
                "TimeoutError('Window boundary reached before the next intact capture')"
                or initial['plan_sha256'] != sha256(root / 'plan.json')
                or initial['captures'] != [name for _, _, name in planned[:-1]]
                or not initial.get('all_matching_bank_policies_exact')):
            raise ValueError('Only the final, never-attempted capture may resume')
        deferred_case, deferred_label, deferred_name = planned[-1]
        if deferred_name != 'dense-hold8s-16n-32-p2-candidate':
            raise ValueError('Not the operator-authorized final HyperLd capture')
        deferred_variant = deferred_case[deferred_label]
        artifacts = {deferred_variant['role']: artifacts[deferred_variant['role']]}
    if not set(artifacts).issubset({'baseline', 'glide', 'rate', 'budget'}):
        raise ValueError('Unexpected Virion experiment role')
    resources = json.loads((root / 'resource-manifest.json').read_text())
    expected = {**{role: {'sha256': artifacts[role]['sha256']} for role in artifacts}, **resources}
    payload = io.BytesIO()
    with tarfile.open(fileobj=payload, mode='w:gz') as tar:
        for name in ('Content', 'Content/Presets'):
            info = tarfile.TarInfo(name)
            info.type = tarfile.DIRTYPE
            info.mode = 0o700
            tar.addfile(info)
        for name, identity in expected.items():
            if PurePosixPath(name).is_absolute() or '..' in PurePosixPath(name).parts:
                raise ValueError('Unexpected HyperLd fixture path')
            source = root / (name + '-arm64') if name in artifacts else root / 'fixture' / name
            if source.is_symlink() or sha256(source) != identity['sha256']:
                raise ValueError('Frozen ARM/resource input changed')
            data = source.read_bytes()
            info = tarfile.TarInfo(name)
            info.size = len(data)
            info.mode = 0o700 if name in artifacts else 0o600
            tar.addfile(info, io.BytesIO(data))
    module = runpy.run_path(str(sdk / 'tools/mpc_remote.py'))
    remote = module['Remote'](device, password=os.environ.get('MPC_SSH_PASSWORD'), alive_count=2)
    owned = None
    report = dict(start_unix=time.time(), device=device, plan_sha256=sha256(root / 'plan.json'),
                  qualifying=[], captures=[], cleanup_verified=False, app_or_plugin_changes=False)
    target.mkdir(exist_ok=True)
    if resume_deferred:
        report['initial_receipt_sha256'] = sha256(initial_path)
        report['deferred_capture_only'] = deferred_name
    own_audio = {}

    def capture(case, variant, mode, name):
        # Fixed Virion probe ABI/fixture; SDK Remote owns command execution.
        left = expiry - time.time()
        if left < max(30, case['seconds'] * 3 + 20):
            raise TimeoutError('Window boundary reached before the next intact capture')
        executable = owned + '/' + variant['role']
        command = shlex.join([executable, *arguments(case, variant, mode,
                             owned + '/rows.csv', owned + '/audio.f32')])
        qroot = shlex.quote(owned)
        script = '\n'.join([
            'set -eu', 'ulimit -c 0', 'unset VIRION_SYNC_HOST_TEST',
            f'cd {qroot}', f'MPC_PLUGIN_FOLDER={qroot} {command} &',
            'virion_probe_pid=$!', 'printf "%s\\n" "$virion_probe_pid" > probe.pid',
            "trap 'kill -TERM \"$virion_probe_pid\" 2>/dev/null || :' HUP INT TERM",
            'set +e', 'wait "$virion_probe_pid"', 'virion_probe_status=$?',
            'trap - HUP INT TERM', 'rm -f probe.pid', 'exit "$virion_probe_status"'])
        rc, stdout, stderr = remote.run(script, timeout=min(45, int(left - 20)))
        if rc:
            write_json(target / (name + '-failure.json'),
                       dict(exit_code=rc, stdout=stdout.decode(errors='replace'), stderr=stderr))
            raise ValueError('ARM probe failed before measurement admission')
        meta = json.loads(stdout)
        if meta['mode'] != mode:
            raise ValueError('Wrong probe mode')
        rc, raw_rows, err = remote.run('cat -- ' + shlex.quote(owned + '/rows.csv'), timeout=10)
        if rc:
            raise ValueError('Cannot read complete callback rows: ' + err)
        rc, raw_pcm, err = remote.run('cat -- ' + shlex.quote(owned + '/audio.f32'), timeout=10)
        if rc:
            raise ValueError('Cannot read complete PCM: ' + err)
        result = analyze(meta, raw_rows, raw_pcm, case, variant)
        with audio_workspace() as scratch:
            trace = scratch / 'callbacks.csv.gz'
            trace.write_bytes(gzip.compress(raw_rows, mtime=0))
            result['callback_trace_sha256'] = sha256(trace)
            (target / (name + '.csv.gz')).write_bytes(trace.read_bytes())
        result.update(case=case['id'], variant=variant)
        key = json.dumps([variant['role'], variant['workers'], case['rate'], case['block'],
                          case['notes'], case['callbacks'], case['pattern']])
        if mode == 'qualify':
            prior = own_audio.get(key)
            if prior is not None and prior != result['output_sha256']:
                raise ValueError('ARM same-role untimed PCM is not deterministic')
            own_audio[key] = result['output_sha256']
        else:
            result['audio_matches_own_untimed'] = own_audio[key] == result['output_sha256']
            if result['zero_miss_pass'] and not result['audio_matches_own_untimed']:
                raise ValueError('Complete zero-miss PCM differs from its own ARM oracle')
        write_json(target / (name + '.json'), result)
        rc, _, err = remote.run('rm -f -- ' + shlex.join([owned + '/rows.csv', owned + '/audio.f32']), timeout=10)
        if rc:
            raise ValueError('Per-capture cleanup failed: ' + err)
        return result

    try:
        info = module['get_info'](remote)
        if info.get('arch') != 'aarch64' or not re.search(r'mpc[ _-]*xl\b', info.get('dt.model', ''), re.I):
            raise ValueError('Target did not identify as the expected ARM64 MPC XL')
        report['device_info'] = {key: info.get(key) for key in
                                ('dt.model', 'arch', 'app', 'uname', 'cpu.count', 'cpu.maxkhz')}
        preflight = '\n'.join([
            'set -eu', 'for virion_exe in /proc/[0-9]*/exe; do',
            'virion_path=$(readlink "$virion_exe" 2>/dev/null) || continue',
            'case "$virion_path" in /tmp/*virion*|/tmp/*voxshift*) printf "BUSY:%s\\n" "$virion_path"; exit 77;; esac',
            'done', 'umask 077', 'mktemp -d /tmp/virion-glide-screen.XXXXXXXX'])
        rc, stdout, err = remote.run(preflight, timeout=15)
        if rc:
            raise ValueError('MPC temporary-probe conflict/setup error: ' + stdout.decode(errors='replace') + err)
        owned = stdout.decode().strip()
        if not re.fullmatch(r'/tmp/virion-glide-screen\.[A-Za-z0-9]+', owned):
            raise ValueError('Unexpected owned device workspace')
        report['owned_device_path'] = owned
        rc, _, err = remote.run('set -e\ncd ' + shlex.quote(owned) + '\ntar -xzf -',
                                stdin=payload.getvalue(), timeout=30)
        if rc:
            raise ValueError('MPC payload staging failed: ' + err)
        rc, stdout, err = remote.run('set -e\ncd ' + shlex.quote(owned) + '\nsha256sum -- ' +
                                    shlex.join(expected), timeout=20)
        actual = {line.split(None, 1)[1].lstrip('*'): line.split()[0] for line in stdout.decode().splitlines()}
        if rc or actual != {name: identity['sha256'] for name, identity in expected.items()}:
            raise ValueError('Staged ARM payload/resource readback differs: ' + err)
        report['staged_files_verified'] = len(actual)
        if resume_deferred:
            result = capture(deferred_case, deferred_variant, 'qualify', 'qualify-deferred')
            prior = json.loads((root / 'device/dense-hold8s-16n-32-p1-candidate.json').read_text())
            if result['output_sha256'] != prior['output_sha256']:
                raise ValueError('Deferred ARM oracle differs from the original frozen candidate')
            report['qualifying'].append('qualify-deferred')
            write_json(target / 'receipt.json', report)
            capture(deferred_case, deferred_variant, 'paced', deferred_name)
            report['captures'].append(deferred_name)
            report['all_planned_captures_complete'] = True
            return
        seen, same_bank = set(), {}
        for case in plan['cases']:
            for label in ('reference', 'candidate'):
                variant = case[label]
                key = (variant['role'], variant['workers'], case['rate'], case['block'],
                       case['notes'], case['callbacks'], case['pattern'])
                if key in seen:
                    continue
                seen.add(key)
                name = 'qualify-' + str(len(seen)).zfill(2)
                result = capture(case, variant, 'qualify', name)
                report['qualifying'].append(name)
                if case['id'] == 'control-same-bank-4n-128':
                    same_bank[label] = result['output_sha256']
                if (variant['role'], variant['workers'], case['block'], case['notes'], case['pattern']) == ('glide', 4, 32, 16, 'held'):
                    capture(case, variant, 'qualify', name + '-repeat')
                    report['qualifying'].append(name + '-repeat')
                write_json(target / 'receipt.json', report)
        if same_bank['reference'] != same_bank['candidate']:
            raise ValueError('Same-bank ARM baseline/candidate PCM differs')
        report['arm_one_bank_audio_exact'] = True
        if plan.get('cross_policy_matching_banks_audio_exact'):
            for case in plan['cases']:
                hashes = []
                for label in ('reference', 'candidate'):
                    variant = case[label]
                    key = json.dumps([variant['role'], variant['workers'], case['rate'], case['block'],
                                      case['notes'], case['callbacks'], case['pattern']])
                    hashes.append(own_audio[key])
                if hashes[0] != hashes[1]:
                    raise ValueError('Dispatch policy changed matching-bank ARM PCM: ' + case['id'])
            report['all_matching_bank_policies_exact'] = True
        for case in plan['cases']:
            for pair, order in enumerate(paired_order(plan['pairs_per_case'])):
                for label in order:
                    name = case['id'] + f'-p{pair}-' + label
                    result = capture(case, case[label], 'paced', name)
                    report['captures'].append(name)
                    print(name, 'missing', result['all_callbacks']['missing_frames'],
                          'execution overruns', result['all_callbacks']['execution_overruns'],
                          'finish misses', result['all_callbacks']['finish_misses'], flush=True)
                    write_json(target / 'receipt.json', report)
        report['all_planned_captures_complete'] = True
    except Exception as error:
        report['error'] = repr(error)
        raise
    finally:
        if owned:
            qroot = shlex.quote(owned)
            owned_executables = '|'.join(shlex.quote(owned + '/' + role) for role in artifacts)
            files = shlex.join([owned + '/' + name for name in expected] +
                              [owned + '/' + name for name in ('rows.csv', 'audio.f32', 'probe.pid')])
            cleanup = '\n'.join([
                'set -eu', f'cd {qroot}', 'virion_pid=$(cat probe.pid 2>/dev/null || :)',
                'case "$virion_pid" in ""|*[!0-9]*) ;; *)',
                'virion_exe=$(readlink "/proc/$virion_pid/exe" 2>/dev/null || :)',
                f'case "$virion_exe" in {owned_executables}) kill -KILL "$virion_pid" 2>/dev/null || :;; esac;; esac',
                'for virion_entry in /proc/[0-9]*/exe; do',
                'virion_exe=$(readlink "$virion_entry" 2>/dev/null) || continue',
                f'case "$virion_exe" in {owned_executables}) exit 78;; esac; done',
                'rm -f -- ' + files,
                'for virion_dir in Content/Presets Content; do [ ! -d "$virion_dir" ] || rmdir -- "$virion_dir"; done',
                'cd /', f'rmdir -- {qroot}', f'test ! -e {qroot}'])
            try:
                rc, stdout, stderr = remote.run(cleanup, timeout=15)
                report['cleanup_verified'] = rc == 0
                if rc:
                    report['cleanup_error'] = dict(exit_code=rc, stdout=stdout.decode(errors='replace'), stderr=stderr)
            except Exception as error:
                report['cleanup_error'] = repr(error)
        remote.close()
        report['end_unix'] = time.time()
        write_json(target / 'receipt.json', report)
        summarize(root)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, required=True)
    parser.add_argument('--sdk', type=Path, required=True)
    parser.add_argument('--device', required=True)
    parser.add_argument('--resume-deferred', action='store_true',
                        help='Only the fixed final HyperLd capture, after fresh explicit authorization')
    args = parser.parse_args()
    main(args.root.resolve(), args.sdk.resolve(), args.device, args.resume_deferred)
