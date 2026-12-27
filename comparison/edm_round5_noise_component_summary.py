"""Summarize bounded TI2 Noise Color instruction witnesses, preserving unresolved state."""
import argparse
import json
from pathlib import Path

from dsp_lab.provenance import sha256, write_json
from reference_diagnostics import check_reference_log

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'private/edm-parity-round5-root'


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--records',type=Path,default=OUT/'noise-check-coefficients.txt')
    parser.add_argument('--stderr',type=Path,default=OUT/'noise-check-coefficients-warp.txt')
    parser.add_argument('--output',default='noise-component-summary.json')
    args=parser.parse_args()
    assert Path(args.output).name==args.output
    source,stderr=args.records,args.stderr
    diagnostics = {p.name: check_reference_log(p) for p in (source, stderr)}
    assert source.read_text().count('MemoryBuffer@213: MMU based DSP memory setup successful') == 1
    rows = {}
    for line in source.read_text().splitlines():
        w = line.split()
        if not w or not w[0].isdigit():
            continue
        mode, color = map(int, w[:2])
        assert (mode, color) not in rows and len(w) == 41
        rows[mode, color] = dict(entry=int(w[2], 16), gain_y0=int(w[3]), feedback_y1=int(w[4]),
                                a=int(w[5]), b=int(w[6]), final_input=int(w[7]),
                                final_output=int(w[8]), output=list(map(int, w[9:])))
    assert set(rows) == {(mode, color) for mode in range(5) for color in range(128) if color != 64}
    errors = {'low': [], 'high': []}
    for (mode, color), row in rows.items():
        low = color < 64
        gain = row['gain_y0'] if low else row['a']
        feedback = row['feedback_y1'] if low else row['a']-row['b']
        previous_input = 0x100000 if mode == 2 else 0
        previous_output = row['b'] if low else 0x100000 if mode == 3 else 0
        for i, actual in enumerate(row['output']):
            x = (0x100000 if mode == 0 else -0x100000 if mode == 4 else 0) if i == 0 else 0
            expected = (gain*(x+(previous_input if low else -previous_input))+feedback*previous_output)//0x400000
            expected = max(-0x800000, min(0x7fffff, expected))
            errors['low' if low else 'high'].append(actual-expected)
            previous_input, previous_output = x, actual
    snapshot = OUT/'noise-warp-inspection-program-join.json'
    live = json.loads(snapshot.read_text())['rows'][0]
    archived = ROOT.parent/'virion-phase-round6/private/ti2-functional-phase-round6/worker003/baseline/observed/program-frame65792-dsp0.hex'
    words = [int(x,16) for x in archived.read_text().split()]
    differences = {k:[words[int(k,16)],v] for k,v in live['private_noise_program_words'].items()
                   if words[int(k,16)] != v}
    assert not differences and live['valid']
    result = dict(scope=__doc__, script_sha256=sha256(Path(__file__)), source_sha256=sha256(source),
                  stderr_sha256=sha256(stderr), diagnostics=diagnostics, isolated_dsp_mmu_mappings=1,
                  build_manifest_sha256=sha256(OUT/'noise-check-build.json'),
                  live_snapshot_sha256=sha256(snapshot), archived_program_sha256=sha256(archived),
                  fresh_archived_instruction_differences=differences, cases=len(rows),
                  private_high_color_pairs_q23={str(c):[rows[0,c]['a'],rows[0,c]['b']] for c in range(65,128)},
                  private_low_color_coefficients_q23={str(c):[rows[0,c]['gain_y0'],rows[0,c]['feedback_y1'],rows[0,c]['b']] for c in range(64)},
                  compact_witnesses={f'{m}:{c}':{**{k:v for k,v in rows[m,c].items() if k!='output'},
                                                'first_eight_outputs':rows[m,c]['output'][:8]}
                                     for m in (0,1,3) for c in (0,32,63,65,96,127)},
                  recurrence_samples={k:len(v) for k,v in errors.items()},
                  naive_q23_recurrence_max_abs_lsb={k:max(map(abs,v)) for k,v in errors.items()},
                  previous_output_slot_changes_output={
                      'low':sum(rows[1,c]['output'] != rows[3,c]['output'] for c in range(64)),
                      'high':sum(rows[1,c]['output'] != rows[3,c]['output'] for c in range(65,128))},
                  zero_input_nonzero_output={
                      'low':sum(any(rows[1,c]['output']) for c in range(64)),
                      'high':sum(any(rows[1,c]['output']) for c in range(65,128))},
                  limitations=['Explicit component entry/state only; no fresh live call-owner/cadence join.',
                               'LP first-block seed uses coefficient accumulator; do not replace with a conventional continuity rule.',
                               'HP integer simplification is bounded, not exact in every witness; no native bit-exact claim.',
                               'No original noise generator/seed/shared-scheduling or physical TI2 parity proof.'])
    write_json(OUT/args.output,result)
    print(json.dumps({k:result[k] for k in ['cases','recurrence_samples','naive_q23_recurrence_max_abs_lsb','previous_output_slot_changes_output']}))


if __name__ == '__main__':
    main()
