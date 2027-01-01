#!/usr/bin/env python3
"""Check canonical TI2 primary source frontend and joined word-vector against original firmware execution."""
import argparse
import importlib.metadata
import json
import shutil
import subprocess
from pathlib import Path

from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('firmware', 'original-source', 'original-build', 'output'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--ubsan', action='store_true')
    profile = parser.add_mutually_exclusive_group()
    profile.add_argument('--advanced', action='store_true',
                         help='Compare advanced descriptors and the ordinary P430 output of mixed pairs')
    profile.add_argument('--mixed-epoch', choices=('split', 'split-body', 'split-reapply',
                                                   'split-reset', 'alternate'),
                         help='Compare the distinct mixed-source and dual-advanced code epochs')
    args = parser.parse_args()
    if args.output.exists():
        raise RuntimeError('Use a fresh receipt')
    root = Path(__file__).resolve().parents[1]
    frozen = [root / 'Makefile', *sorted((root / 'include/virion').glob('*.hpp')),
              root / 'comparison/reference/canonical_primary_frontend_check.cpp',
              root / 'tests/ti2_canonical_primary_frontend_test.cpp', Path(__file__).resolve(),
              root / 'tests/allocation_probe.cpp', root / 'tests/allocation_probe.hpp',
              root / 'research/extract_effect_presets.py']
    before = {str(p.relative_to(root)): sha256(p) for p in frozen}
    scope = ('P72F live descriptor publication for mixed and dual advanced sources plus mixed P430 vectors' if args.advanced
             else 'P72F canonical-memory frontend and continued P430 word vector')
    if args.mixed_epoch:
        scope = f'P72F mixed/dual-advanced {args.mixed_epoch} code transitions and original mixed P430 vectors'
    report = dict(scope=scope, source_sha256=before, runs=[], ubsan=args.ubsan)
    scratch = None
    try:
        with audio_workspace() as scratch:
            source = scratch / 'source'
            for file in frozen:
                copied = source / file.relative_to(root)
                copied.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(file, copied)
            if before != {name: sha256(source / name) for name in before}:
                raise RuntimeError('Fixture source changed during freezing')
            from extract_effect_presets import extract
            _, _, memory, origin = extract(args.firmware.read_bytes())
            if origin['firmware_sha256'] != '8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a':
                raise RuntimeError('Unknown firmware')
            report.update(origin)
            seed = scratch / 'seed'
            with seed.open('w') as stream:
                for area, name in ((0, 'EXTERNAL'), (0, 'P'), (1, 'X'), (2, 'Y')):
                    for address, value in memory[name].items():
                        stream.write(f'{area:x} {address:x} {value:x}\n')
            report['seed_sha256'] = sha256(seed)
            cpu = args.original_source / 'source/cpu/dsp56300/source'
            libs = args.original_build / 'dsp'
            libraries = [libs / p for p in ('dsp56kEmu/libdsp56kEmu.a',
                                            'dsp56kBase/libdsp56kBase.a', 'asmjit/libasmjit.a')]
            report['libraries_sha256'] = {str(p.relative_to(args.original_build)): sha256(p) for p in libraries}
            if args.mixed_epoch:
                provenance = args.original_build / 'provenance.json'
                configuration = (args.original_build / 'CMakeCache.txt').read_text().splitlines()
                backend = json.loads(provenance.read_text())
                if ('DSP56K_FORCE_INTERPRETER:BOOL=ON' not in configuration or
                        'DSP56300_DEBUGGER:BOOL=OFF' not in configuration or not backend['source_stable'] or
                        any(sha256(cpu / name) != expected for name, expected in backend['source_sha256'].items()) or
                        any(backend['libraries_sha256'][name] != expected
                            for name, expected in report['libraries_sha256'].items())):
                    raise RuntimeError('Matching original interpreter configuration required')
                report['interpreter_provenance_sha256'] = sha256(provenance)
            report['dependency_install'] = json.loads(importlib.metadata
                .distribution('freqheads-dsp-lab').read_text('direct_url.json'))
            flags = ['-std=c++17', '-Wall', '-Wextra', '-Werror', '-pedantic',
                     '-I' + str(source / 'include'), '-I' + str(get_include()),
                     '-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            flags += ['-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all'] if args.ubsan else ['-O2']
            if args.mixed_epoch:
                flags += ['-DDSP56K_FORCE_INTERPRETER']
            original, native = scratch / 'original', scratch / 'native'
            variant = (['advanced-' + args.mixed_epoch] if args.mixed_epoch else
                       ['advanced'] if args.advanced else [])
            commands = [
                ('original-build', ['c++', *flags, '-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC',
                                    '-isystem', cpu, '-isystem', cpu / 'asmjit/src',
                                    source / 'comparison/reference/canonical_primary_frontend_check.cpp',
                                    *libraries, '-lpthread', '-o', original]),
                ('original', [original, seed, *variant]),
            ]
            if not args.mixed_epoch:
                commands += [
                    ('native-build', ['c++', *flags, source / 'tests/ti2_canonical_primary_frontend_test.cpp',
                                      source / 'tests/allocation_probe.cpp', '-o', native]),
                    ('native', [native]),
                ]
            for name, command in commands:
                result = subprocess.run(list(map(str, command)), capture_output=True, text=True, timeout=600)
                report['runs'].append(dict(name=name, command=list(map(str, command)),
                                           exit=result.returncode, stdout=result.stdout, stderr=result.stderr))
                if name.endswith('-build') and result.returncode == 0:
                    report.setdefault('binary_sha256', {})[name] = sha256(Path(command[command.index('-o') + 1]))
                print(name, result.returncode, result.stdout[-2000:], result.stderr[-2000:], flush=True)
                if result.returncode or result.stderr:
                    raise RuntimeError(name + ' failed')
                if name == 'original':
                    if (result.stdout.count('MMU based DSP memory setup successful') != 1 or
                            'fallback' in result.stdout.lower() or 'set_m@' in result.stdout):
                        raise RuntimeError('Genuine MMU mapping required')
            report['source_stable'] = before == {name: sha256(source / name) for name in before}
            if not report['source_stable']:
                raise RuntimeError('Source changed')
    finally:
        report['scratch_removed'] = scratch is None or not scratch.exists()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        write_json(args.output, report)


if __name__ == '__main__':
    main()
