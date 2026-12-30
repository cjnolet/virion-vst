#!/usr/bin/env python3
"""Exact original modern Chorus2–6 node graphs, buffer ordering and transactions."""
import argparse
import importlib.metadata
import json
import os
import subprocess
from pathlib import Path
from dsp_lab.cpp import get_include
from dsp_lab.workspace import audio_workspace
from dsp_lab.provenance import sha256, write_json
from extract_effect_presets import extract, require
from extract_biquad_denominator import FIRMWARE_SHA256
from extract_modern_chorus import recover
from extract_tape_delay_word import recover as tape_resources
from extract_distortion_classic_word import control_resource


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('firmware', 'original-source', 'original-build', 'output'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--dsp-include', type=Path)
    parser.add_argument('--tape-oracle-source', type=Path)
    parser.add_argument('--ubsan', action='store_true')
    args = parser.parse_args()
    require(not args.output.exists(), 'Use a fresh receipt')
    require(sha256(args.firmware) == FIRMWARE_SHA256, 'Unexpected firmware')
    root = Path(__file__).resolve().parents[1]
    _, _, memory, origin = extract(args.firmware.read_bytes())
    include = args.dsp_include or get_include()
    maintained = [Path(__file__), root / 'research/extract_modern_chorus.py']
    maintained += [root / 'include/virion' / name for name in (
        'ti2_modern_chorus_word.hpp', 'ti2_modern_chorus_resources.hpp',
        'ti2_modern_chorus_graph.hpp', 'ti2_modern_chorus_runtime.hpp',
        'ti2_chorus_filter_buffer.hpp', 'ti2_gain_buffer.hpp', 'ti2_delay_buffer.hpp',
        'ti2_tape_delay_memory.hpp', 'ti2_tape_delay_word.hpp',
        'ti2_tape_delay_graph.hpp', 'ti2_chorus_multirate.hpp',
        'ti2_classic_delay.hpp', 'ti2_classic_reverb.hpp',
        'ti2_word_output_plan.hpp', 'ti2_word_output_resources.hpp',
        'ti2_word_output_runtime.hpp')]
    original_stems = ('word', 'constructor', 'memory', 'filter_buffer', 'nearest_delay', 'graph')
    maintained += [root / 'comparison/reference' / ('modern_chorus_' + n + '_check.cpp')
                   for n in original_stems]
    maintained += [root / 'tests/ti2_control_modern_chorus_test.cpp']
    hashes = {str(p.relative_to(root)): sha256(p) for p in maintained}
    report = dict(**origin, scope=(
        'Modern Chorus2–6 original-node topology over authenticated private tables, '
        'controlled resolved records/allocations, exact scalar/buffer ordering and '
        'native original-vector transactions; automatic compiler/allocation, live '
        'normal playback and hardware qualification remain separate'),
        development_include_override=bool(args.dsp_include),
        dsp_lab=json.loads(importlib.metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')),
        maintained_sha256=hashes, runs=[])
    report['shared_headers_sha256'] = {name: sha256(include / 'dsp_lab' / name) for name in (
        'runtime_division.hpp', 'runtime_addressing.hpp', 'runtime_memory.hpp',
        'runtime_fixed_filters.hpp', 'runtime_fixed_interpolation.hpp')}
    environment = {k: v for k, v in os.environ.items() if not k.startswith('AGENT078_')}

    def run(name, command, original=False):
        result = subprocess.run(list(map(str, command)), capture_output=True, text=True,
                                timeout=240, env=environment)
        report['runs'].append(dict(name=name, command=list(map(str, command)),
                                  exit=result.returncode, stdout=result.stdout, stderr=result.stderr))
        write_json(args.output, report)
        print(name, result.returncode, result.stdout, result.stderr, flush=True)
        require(result.returncode == 0, name)
        if original:
            bad = ('dsp 56300 error', 'illegal instruction', 'emulatorfault',
                   'memory access failed', 'mmu mapping failed', 'shm_open failed')
            require(result.stdout.count('MMU based DSP memory setup successful') == 1
                    and not result.stderr and not any(s in result.stdout.lower() for s in bad),
                    'Unqualified original MMU/diagnostics')

    try:
        with audio_workspace() as scratch:
            seed, tables = scratch / 'seed', scratch / 'modern.bin'
            payload, recipe = recover(memory)
            tables.write_bytes(payload)
            report['resource_recipe'] = recipe
            report['resource_sha256'] = sha256(tables)
            with seed.open('w') as output:
                for area, name in enumerate(('P', 'X', 'Y')):
                    for address, word in memory[name].items():
                        output.write(f'{area:x} {address:x} {word:x}\n')
                for address, word in memory['EXTERNAL'].items():
                    output.write(f'0 {address:x} {word:x}\n')
            cpu = args.original_source / 'source/cpu/dsp56300/source'
            libs = args.original_build / 'dsp'
            flags = ['-std=c++17', '-Wall', '-Wextra', '-Werror', '-pedantic',
                     '-I' + str(root / 'include'), '-I' + str(include),
                     '-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            flags += ['-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all'] if args.ubsan else ['-O2']
            original_flags = ['-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC',
                              '-isystem', cpu, '-isystem', cpu / 'asmjit/src']
            link = [libs / 'dsp56kEmu/libdsp56kEmu.a', libs / 'dsp56kBase/libdsp56kBase.a',
                    libs / 'asmjit/libasmjit.a', '-lpthread']
            for stem in original_stems:
                binary = scratch / stem
                source = root / 'comparison/reference' / ('modern_chorus_' + stem + '_check.cpp')
                run(stem + '-build', ['c++', *flags, *original_flags, source, *link, '-o', binary])
                run(stem + '-original', [binary, seed, *([tables] if stem == 'graph' else [])], True)
            if args.tape_oracle_source:
                report['tape_regression_source_sha256'] = sha256(args.tape_oracle_source)
                tape, control, binary = scratch / 'tape.bin', scratch / 'controls.bin', scratch / 'tape'
                tape.write_bytes(tape_resources(memory)[0])
                control.write_bytes(control_resource(memory))
                run('tape-regression-build', ['c++', *flags, *original_flags,
                    args.tape_oracle_source, *link, '-o', binary])
                run('tape-regression-original', [binary, seed, tape, control], True)
            for stem in ('ti2_control_modern_chorus', 'ti2_control_classic_chorus',
                         'ti2_word_output', 'ti2_classic_delay_word', 'ti2_classic_reverb',
                         'ti2_control_raw511_late_delay', 'ti2_filterbank_comb'):
                binary = scratch / stem
                run(stem + '-build', ['c++', *flags, root / 'tests' / (stem + '_test.cpp'),
                                      root / 'tests/allocation_probe.cpp', '-o', binary])
                run(stem + '-synthetic', [binary])
                if stem == 'ti2_control_modern_chorus':
                    run(stem + '-original-resources', [binary, tables])
            report['source_stable'] = hashes == {str(p.relative_to(root)): sha256(p) for p in maintained}
            require(report['source_stable'], 'Source changed during qualification')
    finally:
        report['scratch_removed'] = not scratch.exists()
        write_json(args.output, report)


if __name__ == '__main__':
    main()
