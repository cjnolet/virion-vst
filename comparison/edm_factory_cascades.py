"""Named EDM regressions: matched singleton controls through actual full patches."""
import json
import os
from pathlib import Path
import subprocess

from dsp_lab.provenance import sha256, write_json
from dsp_lab.waveform import read_wav, stats, compare
from dsp_lab.workspace import audio_workspace, run_case
from bank import decode_single
from osc_filter_ablation import MATRIX, encode, current_single
from reference_diagnostics import check_reference_log

ROOT = Path(__file__).resolve().parents[1]
PRIVATE = ROOT / 'private/edm-parity-256'
PROJECT = Path.home() / 'Documents/New project 2/virion-mpc/private'
SELECTED = (1, 3, 4, 36, 57, 139, 176, 182, 200, 214)
EFFECT_TARGETS = {62,63,64,65,66,67,68,69,70,71,72,78,81,92,95,96,
                  102,103,104,105,106,107,108,109,110,111,112,117,118,119,127}


def conditions(raw):
    legacy = raw[0] in (9,10)
    off = {105:0,113:0,213:0,258:0,228:0,220:64,223:64,224:64,
           275:0,276:0,225:0,282:0,510:0}
    destinations = {destination for _, destination, _ in MATRIX} | {190,191,284,207,209}
    off.update({i:0 for i in destinations if raw[i] in EFFECT_TARGETS})
    return [('factory', {}), ('mid-base-flat', {220:64}),
            ('all-eq-base-flat', {220:64,223:64,224:64}), ('distortion-off', {228:0}),
            ('eq-base-flat-and-distortion-off', {220:64,223:64,224:64,228:0}),
            ('ring-off', {38 if legacy else 50:0}), ('saturation-off', {49:0}),
            ('effects-and-effect-routes-off', off)]


def main():
    selected = tuple(int(value) for value in os.environ.get('VIRION_CASCADE_PRESETS', ','.join(map(str, SELECTED))).split(','))
    assert selected and len(set(selected)) == len(selected) and all(1 <= number <= 256 for number in selected)
    chord = os.environ.get('VIRION_CASCADE_CHORD') == '1'
    label = os.environ.get('VIRION_CASCADE_LABEL', 'chord' if chord else '')
    assert not label or label.replace('-', '').isalnum()
    output = PRIVATE / ('factory-cascades' + ('-' + label if label else '') + '.json')
    config = json.loads((PRIVATE / 'campaign.json').read_text())
    ref_manifest = json.loads(Path(config['reference_manifest']).read_text())
    reference, firmware = PROJECT / 'osc-filter-parity-20261219/reference', PROJECT / 'ostirus/Access Virus TI.bin'
    assert sha256(reference) == ref_manifest['reference_binary_sha256']
    assert sha256(firmware) == ref_manifest['firmware_sha256']
    resources = config['resources']
    flags = [resources[k] for k in ('ti2-arpeggiator.patterns','ti-wavetables.vwt','classic-waveforms.vcw')] + ['0']
    for flag, key in [('effects','ti2-effect-presets.tables'),('envelopes','ti2-envelope.tables'),
                      ('filters','ti2-filter.tables'),('waves','ti2-waves.t2w'),('oscillators','ti2-oscillators.tables')]:
        flags += ['--ti2-' + flag, resources[key]]
    flags += ['--ti2-classic-keyfollow','1']
    build = ROOT.parent / 'virion-edm-parity-256-eq/build'
    natives = {'baseline':Path(config['renderer']), 'eq':build/'render-eq-consumer-v2',
               'ring':build/'render-ring-routing', 'combined':build/'render-combined-v2'}
    if os.environ.get('VIRION_CASCADE_REVISED_SHELVES') == '1':
        natives = {'baseline':Path(config['renderer']), 'mid-ring-v2':build/'render-combined-v2',
                   'shelves-v3':build/'render-combined-v3',
                   'shelves-v4':ROOT.parent/'virion-edm-parity-256-shelf-v4/build/render-sequence'}
    recipe = ('0 wheel 0 0\n0 pressure 0 0\n0 sustain 0 0\n0 bend 0 0\n'
              '24576 note_on 60 100\n98304 note_off 60 0\n')
    frames, held_begin, held_end = 144000, 36864, 94208
    if chord:
        recipe = Path(config['events']).read_text()
        frames, held_begin, held_end = 288000, 48000, 168000
    result = dict(scope=('Actual full-patch chord interventions.' if chord else 'Actual full-patch singleton controls, not the primary chord bank.') + ' Base-flat edits retain other authored modulation; effects-off also clears known effect-directed destinations.',
                  reference_sha256=sha256(reference),firmware_sha256=sha256(firmware),
                  native_sha256={k:sha256(v) for k,v in natives.items()},
                  resources_sha256=config['resource_sha256'],rate=48000,frames=frames,block=256,
                  notes=[48,55,60] if chord else [60],velocity=100,events=recipe,
                  held_window=[held_begin,held_end],selected=list(selected),rows=[])
    for number in selected:
        task=json.loads((PRIVATE/'tasks'/f'{number:03d}.json').read_text())
        source=Path(task['source']);template=source.read_bytes();name,original=decode_single(template)
        for label,edits in conditions(original):
            row=dict(number=number,id=task['id'],name=name,condition=label,edits=edits)
            expected=list(task['raw_version12'])
            for index,value in edits.items():
                expected[index]=value
                if original[0] in (9,10) and index==38:
                    expected[50]=value
            with audio_workspace() as work:
                try:
                    intended=bytes(edits.get(i,v) for i,v in enumerate(original))
                    patch,events,state=work/'patch.syx',work/'events.tsv',work/'state.syx'
                    patch.write_bytes(encode(intended,template));events.write_text(recipe)
                    if not edits:
                        assert patch.read_bytes()==template
                    row['patch_sha256'],row['events_sha256']=sha256(patch),sha256(events)
                    log=work/'original.log';wav=work/'original.wav'
                    with log.open('w') as stream:
                        run_case([str(reference),'render',str(firmware),str(patch),str(events),'48000',str(frames),'256',str(wav),str(state)],
                                 stdout=stream,stderr=subprocess.STDOUT,check=True,timeout=120)
                    row['diagnostics']=check_reference_log(log,require_mmu=True)
                    _,actual=decode_single(current_single(state.read_bytes(),name))
                    row['readback_differences']={i:[a,b] for i,(a,b) in enumerate(zip(expected,actual)) if a!=b}
                    assert bytes(expected)==actual,row['readback_differences']
                    rate,ref=read_wav(wav);assert rate==48000 and len(ref)==frames
                    row['original']={'audio_sha256':sha256(wav),'full':stats(ref),'held':stats(ref[held_begin:held_end])}
                    row['native']={}
                    for role,binary in natives.items():
                        wav=work/f'{role}.wav';log=work/f'{role}.log'
                        command=[str(binary),str(wav),str(patch),str(events),'48000',str(frames),'256',*flags,'--tempo',str(63+expected[144])]
                        with log.open('w') as stream:
                            run_case(command,stdout=stream,stderr=subprocess.STDOUT,check=True,timeout=120)
                        rate,audio=read_wav(wav);assert rate==48000 and len(audio)==frames
                        row['native'][role]={'audio_sha256':sha256(wav),'full':stats(audio),'held':stats(audio[held_begin:held_end]),
                                             'comparison':compare(ref,audio,rate,0),
                                             'held_comparison':compare(ref[held_begin:held_end],audio[held_begin:held_end],rate,0)}
                    row['valid']=True
                except (AssertionError,ValueError,RuntimeError,subprocess.SubprocessError) as error:
                    row['valid'],row['error']=False,str(error)
                    row['last_logs']={p.name:p.read_text().splitlines()[-12:] for p in work.glob('*.log')}
            row['scratch_removed']=not work.exists();result['rows'].append(row)
            write_json(output,result)
            print(number,name,label,row['valid'],row.get('error',''),flush=True)
            if not row['valid']:
                return 1
    return 0


if __name__=='__main__':
    raise SystemExit(main())
