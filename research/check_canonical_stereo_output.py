#!/usr/bin/env python3
"""Compare the native TI2 main stereo decoder against original ESAI output."""
import argparse
import importlib.metadata
import importlib.util
import json
from pathlib import Path
import shutil

from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace, run_case


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('original-source', 'original-build', 'output'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--sanitize', action='store_true')
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument('--peer-link', action='store_true', help='Compare real dual-ESAI callbacks and queued primary audio')
    modes.add_argument('--clocked-peer', action='store_true',
                       help='Compose native board clocks and peer publication against original port calls')
    args = parser.parse_args()
    if args.output.exists():
        parser.error('Use a fresh receipt')
    root = Path(__file__).resolve().parents[1]
    original = args.original_source.resolve() / 'source'
    build = args.original_build.resolve()
    cpu = original / 'cpu/dsp56300/source'
    adapter = original / 'axel/virusLib/dspMultiTI.cpp'
    single = adapter.with_name('dspSingle.cpp')
    peer = args.peer_link or args.clocked_peer
    comparison = 'canonical_esai_peer_check.cpp' if peer else 'canonical_stereo_output_check.cpp'
    cache = build / 'CMakeCache.txt'
    provenance = build / 'provenance.json'
    original_hashes = {}
    scratch = None
    report = {
        'scope': ('Retained native clock and peer service under authored counter cadence versus original ESAI callbacks and stereo formatter'
                  if args.clocked_peer else
                  'Explicit ESAI slot-interleave with actual original dual-DSP callbacks and main formatter, no firmware or board-deadline claim'
                  if peer else 'Synthetic native stereo transport words versus original standalone output formatter'),
        'driver_sha256': sha256(Path(__file__).resolve()),
        'runs': [],
        'sanitize': args.sanitize,
    }
    try:
        recorded = json.loads(provenance.read_text())
        config = cache.read_text().splitlines()
        if ('DSP56K_FORCE_INTERPRETER:BOOL=ON' not in config or
                'DSP56300_DEBUGGER:BOOL=OFF' not in config or not recorded['source_stable']):
            raise RuntimeError('Matching original CPU build and headers required')
        libraries = [build / 'dsp' / name for name in ('dsp56kEmu/libdsp56kEmu.a',
                                                       'dsp56kBase/libdsp56kBase.a', 'asmjit/libasmjit.a')]
        original_hashes = {cpu / name: expected for name, expected in recorded['source_sha256'].items()}
        original_hashes.update({path: recorded['libraries_sha256'][str(path.relative_to(build))] for path in libraries})
        dependencies = (cache, provenance, adapter, adapter.with_suffix('.h'),
                        adapter.with_name('dspSingle.h'), original / 'framework/synthLib/audiobuffer.h',
                        original / 'framework/synthLib/audioTypes.h')
        if peer:
            dependencies += (single,)
        original_hashes.update({path: sha256(path) for path in dependencies})
        if any(sha256(path) != expected for path, expected in original_hashes.items()):
            raise RuntimeError('Original CPU build provenance mismatch')
        report['original_formatter_sha256'] = sha256(adapter)
        report['original_dependency_sha256'] = {str(path): expected for path, expected in original_hashes.items()}
        report['dependency_install'] = json.loads(importlib.metadata
            .distribution('freqheads-dsp-lab').read_text('direct_url.json'))
        with audio_workspace() as scratch:
            source = scratch / 'source'
            shutil.copytree(root / 'include', source / 'include')
            for relative in (f'comparison/reference/{comparison}',
                             'tests/allocation_probe.cpp', 'tests/allocation_probe.hpp'):
                target = source / relative
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(root / relative, target)
            frozen = {p: sha256(p) for p in source.rglob('*') if p.is_file()}
            report['frozen_source_sha256'] = {str(p.relative_to(source)): digest for p, digest in frozen.items()}
            flags = ['c++', '-std=c++17', '-ffunction-sections', '-fdata-sections',
                     '-DDSP56K_FORCE_INTERPRETER', '-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC',
                     '-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1',
                     '-isystem', original / 'axel', '-isystem', original / 'framework',
                     '-isystem', cpu, '-isystem', cpu / 'asmjit/src']
            flags += (['-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all']
                      if args.sanitize else ['-O2'])
            formatter = scratch / 'original-formatter.o'
            executable = scratch / 'stereo-check'
            commands = [('original-build', [*flags, '-c', adapter, '-o', formatter])]
            original_objects = [formatter]
            if peer:
                single_object = scratch / 'original-dsp-single.o'
                commands.append(('original-single-build', [*flags, '-c', single, '-o', single_object]))
                original_objects.append(single_object)
            commands += [
                ('comparison-build', [*flags, '-Wall', '-Wextra', '-Werror', '-pedantic',
                                      '-I', source / 'include', '-I', get_include(),
                                      source / 'comparison/reference' / comparison,
                                      source / 'tests/allocation_probe.cpp', *original_objects, *libraries,
                                      '-Wl,-dead_strip', '-lpthread', '-o', executable]),
                ('comparison', [executable, 'clocked'] if args.clocked_peer else [executable]),
            ]
            for name, command in commands:
                result = run_case(command, capture_output=True, text=True, timeout=120)
                report['runs'].append(dict(name=name, command=list(map(str, command)), exit=result.returncode,
                                           stdout=result.stdout, stderr=result.stderr))
                print(name, result.returncode, result.stdout, result.stderr, flush=True)
                if result.returncode or result.stderr:
                    raise RuntimeError(name + ' failed')
                if name=='comparison' and peer:
                    if result.stdout.count('MMU based DSP memory setup successful')!=2 or 'fallback' in result.stdout.lower():
                        raise RuntimeError('Both original DSPs require genuine MMU setup')
                    diagnostics = importlib.util.spec_from_file_location('diagnostics', root / 'comparison/reference_diagnostics.py')
                    module = importlib.util.module_from_spec(diagnostics)
                    diagnostics.loader.exec_module(module)
                    log = scratch / 'original.log'
                    log.write_text(result.stdout)
                    report['runs'][-1]['diagnostics'] = module.check_reference_log(log, require_mmu=True)
            report['source_stable'] = all(sha256(path) == expected for path, expected in frozen.items())
            report['original_stable'] = all(sha256(path) == expected for path, expected in original_hashes.items())
            if not report['source_stable'] or not report['original_stable']:
                raise RuntimeError('Comparison source changed')
    finally:
        report['scratch_removed'] = scratch is None or not scratch.exists()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        write_json(args.output, report)


if __name__ == '__main__':
    main()
