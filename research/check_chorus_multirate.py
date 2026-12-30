#!/usr/bin/env python3
"""Exact Rotary helper/state/buffer checks; not complete Rotary or MAIN playback."""
import argparse
import importlib.metadata
import importlib.util
import json
from pathlib import Path
import subprocess

from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract, require
from extract_biquad_denominator import FIRMWARE_SHA256


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('firmware', 'original-source', 'original-build', 'output'):
        parser.add_argument('--' + name, required=True, type=Path)
    parser.add_argument('--actual-y43-context-directory', type=Path)
    parser.add_argument('--ubsan', action='store_true')
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    require(not args.output.exists(), 'Use a fresh receipt')
    require(sha256(args.firmware) == FIRMWARE_SHA256, 'Unknown firmware')
    _, _, memory, origin = extract(args.firmware.read_bytes())
    source = root / 'comparison/reference/chorus_multirate_check.cpp'
    native_source = root / 'tests/ti2_control_chorus_multirate_test.cpp'
    maintained = [source, native_source, Path(__file__), root / 'include/virion/ti2_chorus_multirate.hpp']
    initial = {str(p.relative_to(root)): sha256(p) for p in maintained}
    spec = importlib.util.spec_from_file_location('virion_reference_diagnostics', root / 'comparison/reference_diagnostics.py')
    diagnostics = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(diagnostics)
    report = dict(**origin, scope='Rotary setup/restore/sampler/join/constructors; actual geometry rows, full buffer words, histories and shared scratch. Linear M0/M1/M2 profile. Not complete Rotary, MAIN or hardware qualification.',
                  runs=[], source_sha256=initial, ubsan=args.ubsan,
                  dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')))
    scratch = None
    try:
        with audio_workspace() as scratch:
            cpu = args.original_source / 'source/cpu/dsp56300/source'
            libs = args.original_build / 'dsp'
            libraries = [libs / 'dsp56kEmu/libdsp56kEmu.a', libs / 'dsp56kBase/libdsp56kBase.a', libs / 'asmjit/libasmjit.a']
            report['original_libraries_sha256'] = {str(p.relative_to(args.original_build)): sha256(p) for p in libraries}
            seed = scratch / 'seed'
            with seed.open('w') as output:
                for area, name in enumerate(('P', 'X', 'Y')):
                    for at, word in memory[name].items():
                        output.write(f'{area:x} {at:x} {word:x}\n')
                for at, word in memory['EXTERNAL'].items():
                    output.write(f'0 {at:x} {word:x}\n')
            report['seed_sha256'] = sha256(seed)
            include = Path(get_include())
            flags = ['-std=c++17', '-O1' if args.ubsan else '-O2', '-Wall', '-Wextra', '-Werror', '-pedantic',
                     '-I' + str(root / 'include'), '-I' + str(include), '-isystem',
                     '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            if args.ubsan:
                flags += ['-fsanitize=undefined', '-fno-sanitize-recover=all']

            def run(name, command, original=False):
                command = list(map(str, command))
                result = subprocess.run(command, capture_output=True, text=True, timeout=240)
                entry = dict(name=name, command=command, exit=result.returncode, stdout=result.stdout, stderr=result.stderr)
                report['runs'].append(entry)
                write_json(args.output, report)
                require(result.returncode == 0 and not result.stderr, name + ' failed')
                if original:
                    require(result.stdout.count('MMU based DSP memory setup successful') == 1, 'Missing genuine MMU')
                    log = scratch / (name + '.log')
                    log.write_text(result.stdout)
                    entry['diagnostics'] = dict(**diagnostics.check_reference_log(log), mmu_mappings=1)
                print(name, result.returncode, flush=True)

            binary = scratch / 'original'
            run('original-build', ['c++', *flags, '-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC', '-isystem', cpu,
                                   '-isystem', cpu / 'asmjit/src', source, *libraries, '-lpthread', '-o', binary])
            report['original_binary_sha256'] = sha256(binary)
            run('original-generated', [binary, seed], True)
            if args.actual_y43_context_directory:
                words = []
                report['sampled_context_sha256'] = {}
                for rate in (44100, 48000):
                    path = args.actual_y43_context_directory / f'context-{rate}.json'
                    context = json.loads(path.read_text())
                    require(context['firmware_sha256'] == FIRMWARE_SHA256, 'Wrong context firmware')
                    require(context['diagnostics']['mmu_mappings'] == 2 and context['diagnostics']['emulator_faults'] == 0, 'Invalid context')
                    report['sampled_context_sha256'][str(rate)] = sha256(path)
                    for snapshot in context['snapshots']:
                        for core in snapshot['cores']:
                            word = core['y43']
                            words.append(word - 0x1000000 if word & 0x800000 else word)
                actual = scratch / 'actual-y43'
                actual.write_text(''.join(str(word) + '\n' for word in words))
                report['sampled_y43_words'] = len(words)
                report['sampled_cohort_scope'] = 'Actual sampled Y43 only; remaining state and buffers are explicitly generated. Not full live node-entry snapshots.'
                run('original-sampled-y43', [binary, seed, actual], True)
            native = scratch / 'native'
            run('native-build', ['c++', *flags, native_source, root / 'tests/allocation_probe.cpp', '-o', native])
            run('native-synthetic', [native])
            report['shared_header_sha256'] = {name: sha256(include / 'dsp_lab' / name) for name in ('runtime_integer.hpp', 'runtime_addressing.hpp', 'runtime_memory.hpp')}
            report['source_stable'] = initial == {str(p.relative_to(root)): sha256(p) for p in maintained}
            require(report['source_stable'], 'Source changed during qualification')
    finally:
        report['scratch_removed'] = scratch is None or not scratch.exists()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        write_json(args.output, report)


if __name__ == '__main__':
    main()
