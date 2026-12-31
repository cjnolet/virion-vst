#!/usr/bin/env python3
"""Check actual TI2 canonical pitch and noise initialization against original firmware execution."""
import argparse
import importlib.metadata
import json
import subprocess
import importlib.util
from pathlib import Path

from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('firmware', 'original-source', 'original-build', 'output'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--ubsan', action='store_true')
    parser.add_argument('--context', action='store_true', help='Observe genuine nested callback PC/SC5/SSH/LA')
    parser.add_argument('--force-interpreter', action='store_true')
    args = parser.parse_args()
    if args.output.exists():
        raise RuntimeError('Use a fresh receipt')
    root = Path(__file__).resolve().parents[1]
    spec = importlib.util.spec_from_file_location('virion_reference_diagnostics', root / 'comparison/reference_diagnostics.py')
    diagnostics = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(diagnostics)
    source = root / 'comparison/reference' / ('canonical_full_voice_context_check.cpp' if args.context else 'canonical_full_voice_initialization_check.cpp')
    frozen = [*sorted((root / 'include/virion').glob('*.hpp')),
              source,
              root / 'tests/ti2_canonical_full_voice_initialization_test.cpp', Path(__file__).resolve()]
    before = {str(p.relative_to(root)): sha256(p) for p in frozen}
    report = dict(scope='Uncut564CB/56006/56030/56046/56052 complete initialization/storage; no pending event/fullframe claim',
                  source_sha256=before, runs=[], ubsan=args.ubsan)
    try:
        with audio_workspace() as scratch:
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
            report['reference_backend'] = 'fresh_FORCE_INTERPRETER' if args.force_interpreter else 'historical_JIT_enabled_archives_manual_interpreter_non_IRQ_cohort'
            if args.force_interpreter:
                report['reference_build_provenance_sha256'] = sha256(args.original_build / 'provenance.json')
                build_provenance = json.loads((args.original_build / 'provenance.json').read_text())
                for library in libraries:
                    key = str(library.relative_to(args.original_build))
                    if sha256(library) != build_provenance['libraries_sha256'][key]:
                        raise RuntimeError('Reference archive differs from interpreter build provenance')
            report['context_cohort'] = args.context
            report['libraries_sha256'] = {str(p.relative_to(args.original_build)): sha256(p) for p in libraries}
            report['dependency_install'] = json.loads(importlib.metadata
                .distribution('freqheads-dsp-lab').read_text('direct_url.json'))
            flags = ['-std=c++17', '-Wall', '-Wextra', '-Werror', '-pedantic',
                     '-I' + str(root / 'include'), '-I' + str(get_include()),
                     '-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            if args.force_interpreter:
                flags += ['-DDSP56K_FORCE_INTERPRETER']
            flags += ['-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all'] if args.ubsan else ['-O2']
            original, native = scratch / 'original', scratch / 'native'
            commands = [
                ('original-build', ['c++', *flags, '-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC',
                                    '-isystem', cpu, '-isystem', cpu / 'asmjit/src',
                                    source,
                                    *libraries, '-lpthread', '-o', original]),
                ('original', [original, seed]),
                ('native-build', ['c++', *flags, root / 'tests/ti2_canonical_full_voice_initialization_test.cpp',
                                  root / 'tests/allocation_probe.cpp', '-o', native]),
                ('native', [native])]
            for name, command in commands:
                result = subprocess.run(list(map(str, command)), capture_output=True, text=True, timeout=600)
                report['runs'].append(dict(name=name, command=list(map(str, command)),
                                           exit=result.returncode, stdout=result.stdout, stderr=result.stderr))
                print(name, result.returncode, result.stdout[-2000:], result.stderr[-2000:], flush=True)
                if result.returncode or result.stderr:
                    raise RuntimeError(name + ' failed')
                if name == 'original':
                    log = scratch / 'original.log'
                    log.write_text(result.stdout + result.stderr)
                    report['reference_diagnostics'] = diagnostics.check_reference_log(log)
                    if result.stdout.count('MMU based DSP memory setup successful') != 1 or 'fallback' in result.stdout.lower() or 'set_m@' in result.stdout or 'Configured multiple' in result.stdout:
                        raise RuntimeError('Genuine MMU mapping required')
            report['source_stable'] = before == {str(p.relative_to(root)): sha256(p) for p in frozen}
            if not report['source_stable']:
                raise RuntimeError('Source changed')
    finally:
        report['scratch_removed'] = not scratch.exists()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        write_json(args.output, report)


if __name__ == '__main__':
    main()
