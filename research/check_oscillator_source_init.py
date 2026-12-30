#!/usr/bin/env python3
"""Qualify literal pitch/phase/noise initialization and excitation words."""
import argparse
import subprocess
from pathlib import Path
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace
from extract_lfo_word_resources import COMMAND_SHA256
from extract_oscillator_source_init import extract


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('internal-words', 'program-words', 'command-words', 'original-source',
                 'original-build', 'dsp-include', 'output'):
        parser.add_argument('--' + name, type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    if sha256(args.command_words) != COMMAND_SHA256:
        parser.error('The original loader stream differs from its authenticated input')
    report = dict(scope='Original P4FB02/P4FD85 initialization, phase-cache composition and P905 excitation vectors; not the primary oscillator waveform renderer',
                  seed=420042, inputs={name: sha256(path) for name, path in (
                      ('internal_words', args.internal_words), ('program_words', args.program_words),
                      ('command_words', args.command_words))}, sources={})
    for name in ('include/virion/ti2_oscillator_source_init.hpp', 'include/virion/ti2_quality_owner.hpp', 'include/virion/ti2_part_control_owner.hpp',
                 'comparison/reference/oscillator_source_init_check.cpp',
                 'tests/ti2_oscillator_source_init_test.cpp', 'research/extract_oscillator_source_init.py'):
        report['sources'][name] = sha256(root/name)
    with audio_workspace() as scratch:
        resource = scratch/'initializer.words'
        resource.write_text(extract([int(w, 16) for w in args.command_words.read_text().split()]))
        report['resource_sha256'] = sha256(resource)
        cpu = args.original_source/'source/cpu/dsp56300/source'
        libs = args.original_build/'dsp'
        common = ['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror',
                  '-I'+str(root/'include'), '-I'+str(args.dsp_include),
                  '-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
        binary = scratch/'check'
        cmd = [*common, '-O2', '-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC',
               '-isystem', str(cpu), '-isystem', str(cpu/'asmjit/src'),
               str(root/'comparison/reference/oscillator_source_init_check.cpp'),
               str(libs/'dsp56kEmu/libdsp56kEmu.a'), str(libs/'dsp56kBase/libdsp56kBase.a'),
               str(libs/'asmjit/libasmjit.a'), '-lpthread', '-o', str(binary)]
        p = subprocess.run(cmd, capture_output=True, text=True)
        report['compile'] = dict(status=p.returncode, stdout=p.stdout, stderr=p.stderr)
        if not p.returncode:
            p = subprocess.run([str(binary), str(args.internal_words), str(args.program_words), str(resource)],
                               capture_output=True, text=True, timeout=90)
            report['original'] = dict(status=p.returncode, stdout=p.stdout, stderr=p.stderr,
                                      mmu_mappings=p.stdout.count('MMU based DSP memory setup successful'))
        report['native'] = []
        for name, flags in [('O2', ['-O2']), ('UBSan', ['-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all'])]:
            binary = scratch/name
            cmd = [*common, '-pedantic', *flags, str(root/'tests/ti2_oscillator_source_init_test.cpp'),
                   str(root/'tests/allocation_probe.cpp'), '-o', str(binary)]
            p = subprocess.run(cmd, capture_output=True, text=True)
            row = dict(name=name, compile_status=p.returncode, compile_stderr=p.stderr)
            if not p.returncode:
                p = subprocess.run([str(binary)], capture_output=True, text=True)
                row.update(status=p.returncode, stdout=p.stdout, stderr=p.stderr)
            report['native'].append(row)
    report['scratch_removed'] = not scratch.exists()
    write_json(args.output, report)
    if report['compile']['status'] or report['original']['status'] or report['original']['stderr'] or report['original']['mmu_mappings'] != 1:
        raise RuntimeError('Original initializer qualification failed; see receipt')
    if any(r['compile_status'] or r.get('status', 1) for r in report['native']):
        raise RuntimeError('Native initializer qualification failed; see receipt')
    print(report['original']['stdout'])


if __name__ == '__main__':
    main()
