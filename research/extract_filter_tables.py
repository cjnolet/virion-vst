#!/usr/bin/env python3
"""Prepare private classic-filter resources from the user's TI2 loader stream."""
import argparse
from pathlib import Path
from reconstruct_dsp import reconstruct


def extract(words, version=2):
    _, memory = reconstruct(words)
    program = {**memory['EXTERNAL'], **memory['P']}
    for address, expected in {0xa05: 0x44f400, 0xa06: 0x800,
                              0xa0d: 0x46b58, 0xa1d: 0x46c78,
                              0xad9: 0xf098c0, 0x50238: 0x21e579,
                              0x50001: 0x0b74ce, 0x50041: 0x05a7fb, 0x14b: 0x05ba8a}.items():
        if program.get(address) != expected:
            raise ValueError('Unrecognized TI2 filter instruction anchors')
    def signed(word): return word-0x1000000 if word & 0x800000 else word
    sections = [('feedback', 0x46b58, 288), ('frequency', 0x46c78, 32),
                ('gain0', 0x46af4, 9), ('gain1', 0x46afd, 9),
                ('gain2', 0x46b06, 9), ('gain3', 0x46b0f, 9),
                ('analogResonance', 0x5a7e2, 17), ('analogWarp', 0x5a7fa, 18),
                ('exponential', 0x5ba8a, 65)]
    result = {name: [signed(memory['EXTERNAL'][start+i]) for i in range(count)]
              for name, start, count in sections}
    if version >= 3:
        result['balanceCurve'] = [signed(memory['EXTERNAL'][0x48486+i]) for i in range(9)]
        result['parallelProfile'] = [signed(memory[area][address])
                                     for address in range(0xb3d, 0xb40) for area in ('X', 'Y')]
    if version >= 4:
        external = memory['EXTERNAL']
        hard = [external[0x453f0 + i] for i in range(4)]
        if hard != [0x100, 0x45b61, 0xb62, 0x45440]:
            raise ValueError('Unrecognized TI2 Hard voice saturation record')
        result['hardInputGain'] = [signed(external[0x4541c + i]) for i in range(9)]
        result['hardOutputGain'] = [signed(external[hard[3] + i]) for i in range(9)]
        result['hardCurve'] = [signed(external[hard[1] + i]) for i in range(-256, 258)]
    if version >= 5:
        shaper = [external[0x453F8 + i] for i in range(4)]
        if shaper != [0x40, 0x400C2, 0x50297, 0x45452]:
            raise ValueError('Unrecognized TI2 Shaper voice saturation record')
        result['shaperOutputGain'] = [signed(external[shaper[3] + i]) for i in range(9)]
        result['shaperCurve'] = [signed(external[shaper[1] + i]) for i in range(-64, 66)]
    if version >= 6:
        digital = [external[0x453F4 + i] for i in range(4)]
        if digital[2:] != [0x502CD, 0x45449]:
            raise ValueError('Unrecognized TI2 Digital voice saturation record')
        result['digitalOutputGain'] = [signed(external[digital[3] + i]) for i in range(9)]
        if any(word <= 0 for word in result['digitalOutputGain']):
            raise ValueError('Invalid TI2 Digital output gain table')
    if version == 7:
        cells, curve, entry, post_gain = [external[0x453E8 + i] for i in range(4)]
        if cells != 256 or entry != 0xb62:
            raise ValueError('Unrecognized TI2 Soft voice saturation record')
        result['softOutputGain'] = [signed(external[post_gain + i]) for i in range(9)]
        result['softCurve'] = [signed(external[curve + i]) for i in range(-cells, cells + 2)]
        if any(word <= 0 for word in result['softOutputGain']) or result['softCurve'][cells] != 0:
            raise ValueError('Invalid TI2 Soft gain or transfer table')
    if version >= 8:
        for mode, (name, center, gain) in enumerate((
                ('light', 0x4555B, 0x45425),
                ('soft', 0x4575D, 0x4542E),
                ('middle', 0x4595F, 0x45437)), start=1):
            descriptor = [external[0x453E0 + mode*4 + i] for i in range(4)]
            if descriptor != [0x100, center, 0xB62, gain]:
                raise ValueError(f'Unrecognized TI2 {name} voice saturation record')
            result[name+'OutputGain'] = [signed(external[gain+i]) for i in range(9)]
            result[name+'Curve'] = [signed(external[center+i]) for i in range(-256, 258)]
        entries = (0x502E6, 0x50305, 0x50339, 0x50328, 0x5036D, 0x50376, 0x5037F, 0x50388)
        for mode, entry in enumerate(entries, start=7):
            descriptor = [external[0x453E0 + mode*4 + i] for i in range(4)]
            if descriptor != [0, 1, entry, mode-6]:
                raise ValueError(f'Unrecognized TI2 voice saturation record for mode {mode}')
        result['voiceSaturationBitGain'] = [signed(external[0x46CA1+i]) for i in range(9)]
        result['voiceSaturationRate'] = [signed(external[0x46CAA+i]) for i in range(23)]
        result['voiceSaturationFilter'] = [signed(external[0x46CC1+i]) for i in range(64)]
        result['voiceSaturationRateCompensation'] = [signed(external[i])
                                                   for i in (0x484BD, 0x484BF, 0x484C1, 0x484C3)]
    return result, program


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command_words', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--verification-image', type=Path)
    parser.add_argument('--version', type=int, choices=[2, 3, 4, 5, 6, 7, 8], default=2)
    args = parser.parse_args()
    tables, program = extract([int(w, 16) for w in args.command_words.read_text().split()], args.version)
    lines = [f'VirionFilterTables {args.version}']
    for name, values in tables.items(): lines += [name, ' '.join(map(str, values))]
    args.output.write_text('\n'.join(lines)+'\n')
    if args.verification_image:
        addresses = [*range(0xa05, 0xa91), *range(0x50238, 0x50249),
                     *range(0x143, 0x15a), *range(0x1a8, 0x1b4), *range(0x50001, 0x5007f), *range(0x5018c, 0x5019b)]
        if args.version >= 3:addresses += [*range(0x1a8, 0x1cc), *range(0x9c3, 0x9cf)]
        if args.version >= 4:addresses += [*range(0xb62, 0xb8a), *range(0x5042a, 0x5043d)]
        if args.version >= 5:addresses.extend(range(0x50297,0x502CD))
        if args.version >= 6:addresses.extend(range(0x502CD,0x502E6))
        if args.version >= 8:addresses.extend(range(0x502E6,0x5040F))
        args.verification_image.write_text(''.join(f'{a:x} {program[a]:06x}\n' for a in addresses))
    print('Prepared private filter resources; no firmware executes in native audio')


if __name__ == '__main__': main()
