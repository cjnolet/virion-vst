#!/usr/bin/env python3
"""Qualify the original ordinary source-owner component; no full audio claim."""
import argparse
import subprocess
from pathlib import Path
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace
from extract_lfo_word_resources import COMMAND_SHA256, extract


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('internal-words', 'program-words', 'command-words', 'original-source',
                 'original-build', 'dsp-include', 'output'):
        parser.add_argument('--' + name, type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    if sha256(args.command_words) != COMMAND_SHA256:
        parser.error('command.words differs from the authenticated original loader')
    report = dict(scope='Original P922, four-envelope/three-LFO initialization, and ordinary no-matrix P5648D source owner; not a complete P564CB backend or original audio renderer',
                  seed=360036, inputs={name: sha256(path) for name, path in (
                      ('internal_words', args.internal_words), ('program_words', args.program_words),
                      ('command_words', args.command_words))},
                  sources={str(path.relative_to(root)): sha256(path) for path in (
                      root/'include/virion/ti2_source_owner.hpp',
                      root/'comparison/reference/source_owner_check.cpp')})
    with audio_workspace() as scratch:
        resource = scratch/'lfo.words'
        resource.write_text(extract([int(word, 16) for word in args.command_words.read_text().split()]))
        report['resource_sha256'] = sha256(resource)
        binary = scratch/'check'
        emulator = args.original_source/'source/cpu/dsp56300/source'
        lib = args.original_build/'dsp'
        command = ['c++', '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror',
                   '-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC', '-I'+str(root/'include'),
                   '-I'+str(args.dsp_include), '-isystem', str(emulator),
                   '-isystem', str(emulator/'asmjit/src'), '-isystem',
                   '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1',
                   str(root/'comparison/reference/source_owner_check.cpp'),
                   str(lib/'dsp56kEmu/libdsp56kEmu.a'), str(lib/'dsp56kBase/libdsp56kBase.a'),
                   str(lib/'asmjit/libasmjit.a'), '-lpthread', '-o', str(binary)]
        compiled = subprocess.run(command, capture_output=True, text=True)
        report['compile'] = dict(command=command, status=compiled.returncode,
                                 stdout=compiled.stdout, stderr=compiled.stderr)
        if not compiled.returncode:
            result = subprocess.run([str(binary), str(args.internal_words), str(args.program_words), str(resource)],
                                    capture_output=True, text=True, timeout=90)
            report['original'] = dict(status=result.returncode, stdout=result.stdout, stderr=result.stderr,
                                      mmu_mappings=result.stdout.count('MMU based DSP memory setup successful'))
    report['scratch_removed'] = not scratch.exists()
    write_json(args.output, report)
    if compiled.returncode or report['original']['status'] or report['original']['stderr'] or report['original']['mmu_mappings'] != 1:
        raise RuntimeError('Original source-owner qualification failed; see receipt')
    print(report['original']['stdout'])


if __name__ == '__main__':
    main()
