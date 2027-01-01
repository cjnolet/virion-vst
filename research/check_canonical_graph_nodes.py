#!/usr/bin/env python3
"""Check actual TI2 canonical gain/mix/ramp nodes against original firmware execution."""
import argparse
import importlib.metadata
import json
import shutil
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
    cohort = parser.add_mutually_exclusive_group()
    cohort.add_argument('--work-call', action='store_true')
    cohort.add_argument('--main-prefix', action='store_true',
                        help='Check the actual MAIN detector reset, cell copy, history gate and ring drain')
    cohort.add_argument('--main-output-nodes', action='store_true',
                        help='Check MAIN high-pass coefficient/filter and dry gain register boundaries')
    cohort.add_argument('--main-analog-boost', action='store_true',
                        help='Check MAIN Analog Boost interpolation and shaping register boundaries')
    cohort.add_argument('--main-raw511', action='store_true',
                        help='Check the retained late MAIN Raw511 allocation and delay nodes')
    parser.add_argument('--force-interpreter', action='store_true')
    args = parser.parse_args()
    if args.output.exists():
        raise RuntimeError('Use a fresh receipt')
    root = Path(__file__).resolve().parents[1]
    spec = importlib.util.spec_from_file_location('virion_reference_diagnostics', root / 'comparison/reference_diagnostics.py')
    diagnostics = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(diagnostics)
    scripts = (Path(__file__).resolve(), root / 'research/extract_effect_presets.py',
               root / 'comparison/reference_diagnostics.py', root / 'requirements-dsp-lab.txt')
    probe = 'comparison/reference/canonical_graph_nodes_check.cpp'
    native_test = 'tests/ti2_canonical_graph_nodes_test.cpp'
    allocation = 'tests/allocation_probe.cpp'
    script_hashes = {str(path.relative_to(root)): sha256(path) for path in scripts}
    scope = ('MAIN detector reset, scalar copy, current/previous gate, and voice-ring drain'
             if args.main_prefix else 'MAIN high-pass and dry gain memory and register boundaries'
             if args.main_output_nodes else 'MAIN Analog Boost interpolation and shaping'
             if args.main_analog_boost else 'MAIN Raw511 retained allocation and delay'
             if args.main_raw511 else 'Gain/mix/ramp nodes with optional supervisor and ring-meter join')
    report = dict(scope=scope, runs=[], ubsan=args.ubsan, work_call=args.work_call,
                  main_prefix=args.main_prefix, main_output_nodes=args.main_output_nodes,
                  main_analog_boost=args.main_analog_boost, main_raw511=args.main_raw511)
    scratch = None
    try:
        with audio_workspace() as scratch:
            snapshot = scratch / 'source'
            shutil.copytree(root / 'include', snapshot / 'include')
            for name in (probe, native_test, allocation, 'tests/allocation_probe.hpp'):
                target = snapshot / name
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(root / name, target)
            source_hashes = {str(path.relative_to(snapshot)): sha256(path)
                             for path in sorted(snapshot.rglob('*')) if path.is_file()}
            report['source_sha256'] = {**script_hashes, **source_hashes}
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
            report['force_interpreter'] = args.force_interpreter
            if args.force_interpreter:
                provenance = args.original_build / 'provenance.json'
                report['reference_build_provenance_sha256'] = sha256(provenance)
                recorded = json.loads(provenance.read_text())['libraries_sha256']
                for library in libraries:
                    if sha256(library) != recorded[str(library.relative_to(args.original_build))]:
                        raise RuntimeError('Reference archive differs from interpreter build provenance')
            report['libraries_sha256'] = {str(p.relative_to(args.original_build)): sha256(p) for p in libraries}
            report['dependency_install'] = json.loads(importlib.metadata
                .distribution('freqheads-dsp-lab').read_text('direct_url.json'))
            flags = ['-std=c++17', '-Wall', '-Wextra', '-Werror', '-pedantic',
                     '-I' + str(snapshot / 'include'), '-I' + str(get_include()),
                     '-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            flags += ['-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all'] if args.ubsan else ['-O2']
            if args.force_interpreter:
                flags += ['-DDSP56K_FORCE_INTERPRETER']
            original, native = scratch / 'original', scratch / 'native'
            commands = [
                ('original-build', ['c++', *flags, '-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC',
                                    '-isystem', cpu, '-isystem', cpu / 'asmjit/src',
                                    snapshot / probe,
                                    *libraries, '-lpthread', '-o', original]),
                ('original', [original, seed] + (['--work-call'] if args.work_call else
                                                 ['--main-prefix'] if args.main_prefix else
                                                 ['--main-output-nodes'] if args.main_output_nodes else
                                                 ['--main-analog-boost'] if args.main_analog_boost else
                                                 ['--main-raw511'] if args.main_raw511 else [])),
                ('native-build', ['c++', *flags, snapshot / native_test, snapshot / allocation, '-o', native]),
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
            report['source_stable'] = (all(sha256(root / name) == value for name, value in script_hashes.items())
                                       and all(sha256(snapshot / name) == value for name, value in source_hashes.items()))
            if not report['source_stable']:
                raise RuntimeError('Source changed')
    finally:
        report['scratch_removed'] = scratch is None or not scratch.exists()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        write_json(args.output, report)


if __name__ == '__main__':
    main()
