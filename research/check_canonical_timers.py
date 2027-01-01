#!/usr/bin/env python3
"""Compare the native TI2 PWM timer owner with the original board model."""

import argparse
import importlib.metadata
import json
import shutil
import subprocess
import sys
from pathlib import Path

from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace

from extract_biquad_denominator import FIRMWARE_SHA256
from extract_effect_presets import extract, require


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ('firmware', 'original-source', 'original-build', 'output'):
        parser.add_argument('--' + key, type=Path, required=True)
    parser.add_argument('--ubsan', action='store_true')
    args = parser.parse_args()
    require(not args.output.exists() and sha256(args.firmware) == FIRMWARE_SHA256,
            'Use a fresh receipt and the authenticated local TI2 loader')
    root = Path(__file__).resolve().parents[1]
    sys.path.insert(0, str(root / 'comparison'))
    from reference_diagnostics import check_reference_log

    source_root = args.original_source.resolve() / 'source/cpu/dsp56300/source'
    build = args.original_build.resolve()
    names = ('dsp/dsp56kEmu/libdsp56kEmu.a', 'dsp/dsp56kBase/libdsp56kBase.a',
             'dsp/asmjit/libasmjit.a')
    libraries = [build / name for name in names]
    provenance = build / 'provenance.json'
    pin = 'a5805e7b7645f9d62a6ecd4030991bab52bf9edf'
    dependency = json.loads(importlib.metadata.distribution('freqheads-dsp-lab')
                            .read_text('direct_url.json'))
    require(dependency.get('vcs_info', {}).get('commit_id') == pin, 'Pinned DSP Lab required')
    archives = dict(zip(names, map(sha256, libraries)))
    original = json.loads(provenance.read_text())
    require(original['source_stable'] and original['libraries_sha256'] == archives and
            original['mode_probe']['stdout'] == 'PASS g_useJIT=false FORCE_INTERPRETER\n',
            'Use matching qualified interpreter archives')
    require(all(sha256(source_root / name) == wanted
                for name, wanted in original['source_sha256'].items()), 'Original timer source differs')
    report = dict(scope='Original P4F34D timer setup, Timer PWM counter/MMIO, prelude deadlines and queued IRQs',
                  firmware_sha256=FIRMWARE_SHA256, original_build_sha256=sha256(provenance),
                  libraries_sha256=archives, dependency_install=dependency, ubsan=args.ubsan, runs=[])
    scratch = None
    try:
        with audio_workspace() as scratch:
            probe = root / 'comparison/reference/canonical_timers_check.cpp'
            header = root / 'include/virion/ti2_canonical_timers.hpp'
            native_sources = [root / 'tests' / name for name in (
                'ti2_canonical_timers_test.cpp', 'allocation_probe.cpp', 'allocation_probe.hpp'
            )]
            frozen = scratch / 'include/virion'
            frozen.mkdir(parents=True)
            shutil.copyfile(header, frozen / header.name)
            shutil.copyfile(probe, scratch / probe.name)
            for source in native_sources:
                shutil.copyfile(source, scratch / source.name)
            report['sha256'] = {p.name: sha256(p) for p in
                                (frozen / header.name, scratch / probe.name, Path(__file__),
                                 *(scratch / p.name for p in native_sources))}
            _, _, memory, _ = extract(args.firmware.read_bytes())
            seed = scratch / 'loader'
            with seed.open('w') as stream:
                for area, segment in ((0, 'EXTERNAL'), (0, 'P'), (1, 'X'), (2, 'Y')):
                    for address, value in memory[segment].items():
                        stream.write(f'{area:x} {address:x} {value:x}\n')
            report['seed_sha256'] = sha256(seed)
            opt = ['-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all'] if args.ubsan else ['-O2']
            binary = scratch / 'reference'
            native = scratch / 'native'
            flags = ['c++', *opt, '-std=c++17', '-Wall', '-Wextra', '-Werror', '-pedantic',
                     '-I', scratch / 'include', '-I', get_include(),
                     '-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            commands = [
                ('build', [*flags, '-DDSP56K_FORCE_INTERPRETER', '-DDSP56300_DEBUGGER=0',
                           '-DASMJIT_STATIC', '-isystem', source_root, '-isystem',
                           source_root / 'asmjit/src', scratch / probe.name,
                           *libraries, '-lpthread', '-o', binary]),
                ('original', [binary, seed]),
                ('native-build', [*flags, *(scratch / p.name for p in native_sources[:2]), '-o', native]),
                ('native', [native])
            ]
            for label, command in commands:
                argv = list(map(str, command))
                try:
                    run = subprocess.run(argv, cwd=scratch, capture_output=True, text=True, timeout=180)
                except subprocess.TimeoutExpired as error:
                    report['runs'].append(dict(name=label, command=argv, timeout=error.timeout,
                                               stdout=(error.stdout or b'').decode(errors='replace'),
                                               stderr=(error.stderr or b'').decode(errors='replace')))
                    raise
                report['runs'].append(dict(name=label, command=argv, exit=run.returncode,
                                           stdout=run.stdout, stderr=run.stderr))
                require(run.returncode == 0 and not run.stderr, label + ' failed; see private receipt')
                if label == 'build':
                    report['binary_sha256'] = sha256(binary)
                elif label == 'original':
                    log = scratch / 'reference.log'
                    log.write_text(run.stdout)
                    mappings = run.stdout.count('MMU based DSP memory setup successful')
                    require(mappings == 16 and 'fallback' not in run.stdout.lower(),
                            'Genuine per-case MMU mappings required')
                    report['diagnostics'] = dict(check_reference_log(log), mmu_mappings=mappings)
                    print(run.stdout.splitlines()[-1], flush=True)
                elif label == 'native-build':
                    report['native_binary_sha256'] = sha256(native)
                else:
                    print(run.stdout.strip(), flush=True)
            require(all(sha256(p) == report['sha256'][p.name]
                        for p in (probe, header, Path(__file__), *native_sources)),
                    'Timer oracle source changed during run')
            report['source_stable'] = True
    finally:
        report['scratch_removed'] = scratch is None or not scratch.exists()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        write_json(args.output, report)


if __name__ == '__main__':
    main()
