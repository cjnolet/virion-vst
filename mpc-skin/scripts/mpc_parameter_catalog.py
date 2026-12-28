"""Virion's physical host parameter sections and stable picker names."""
import re
from collections import Counter

SECTIONS=('Main','Osc 1','Osc 2','Osc 3','Osc Mix','Filters','Envelopes',
          'LFO 1','LFO 2','LFO 3','Modulation','Arpeggiator','Effects',
          'Settings','Presets','Editor')


def section(identity):
    if identity.startswith('browser.'): return 14
    if identity.startswith('visual.'): return 15
    if identity.startswith('ui.'):
        for slot in range(1,4):
            if re.fullmatch(rf'ui\.osc{slot}\.knob\.\d+',identity): return slot
        if identity.startswith('ui.arp.velocity.'): return 11
        if identity in ('ui.lfo0.waveform','ui.lfo1.waveform'): return 7+int(identity[6])
        if identity=='ui.filter2.cutoffOrOffset': return 5
        if identity=='ui.voice.mono': return 13
        if identity in ('ui.qlink.8','ui.qlink.9','ui.qlink.10'): return 0
        return 15
    if identity in ('project.masterVolume','gain','pan','tiModulation.punch') or identity.startswith(('macro.','tiModulation.soft')): return 0
    if identity.startswith(('project.','tiModulation.bend')) or identity in ('keyMode','tiModulation.portamento'): return 13
    if identity.startswith('effects.'): return 12
    if identity.startswith(('arpeggiator.','arpStep')): return 11
    if identity.startswith(('amplitude','ti2Amplitude','filterEnvelope','ti2FilterEnvelope','modEnvelope')): return 6
    for slot in range(3):
        if identity.startswith((f'lfo{slot}.',f'tiModulation.lfo{slot}.',f'tiModulation.lfo{slot+1}Depth')): return 7+slot
    if identity.startswith('tiModulation.lfo3'): return 9
    if identity.startswith(('matrix','mod','tiModulation.slot')): return 10
    if identity=='tiModulation.filterOsc2PitchDepth': return 2
    if identity.startswith(('filter','cutoff','resonance','ti2ClassicFilters','ti2Serial')) or identity in ('ti2ParallelMix','analogDriveRaw','keyTracking','velocityToCutoff','tiModulation.filterFmDepth'): return 5
    for slot in range(3):
        if identity.startswith(tuple(f'{kind}{slot}.' for kind in ('source','classic','wavetable','grain','hyper','wavePWM'))): return slot+1
    if identity.startswith('oscillator3'): return 3
    if identity in ('oscillator1','oscillator1Semitones','pulseWidth','ti2CoarseRaw0','ti2KeyfollowRaw0'): return 1
    if identity in ('oscillator2','oscillator2Semitones','pulseWidth2','detuneCents','ti2CoarseRaw1','ti2KeyfollowRaw1'): return 2
    if identity.startswith(('oscillator','unison','sub','noise','fm','ti2Unison','ti2Wave','ti2Classic','ti2Osc','ti2Pitch','ti2Transpose','ti2Fine','tiModulation.classic')) or identity in ('tiModulation.noiseColor','tiModulation.velocityFmDepth','ringModLevel'): return 4
    return 15


def picker_base(parameter):
    identity=parameter['id']
    if identity in ('ui.qlink.8','ui.qlink.9','ui.qlink.10'):
        return f'Soft Knob {int(identity.rsplit(".",1)[1])-7}'
    match=re.fullmatch(r'tiModulation\.slot(\d+)\.(source|destination\d|amount\d)',identity)
    if match:
        slot,field=match.groups()
        field=re.sub(r'(destination|amount)(\d)',lambda m:f'{m[1].title()} {int(m[2])+1}',field)
        return f'Slot {int(slot)+1} {field.title()}'
    name=re.sub(r'^Ti Modulation\.?\s*','',parameter['name'],flags=re.I)
    name=re.sub(r'([a-z])([A-Z])',r'\1 \2',name).replace('.',' ')
    return ' '.join(name.split())


def _limit(text,maximum=31):
    return text.encode('utf-8')[:maximum].decode('utf-8',errors='ignore').rstrip()


def catalog(parameters):
    """One unique <=31-byte name per canonical ID, sorted by its visible text."""
    names=[_limit(f'{SECTIONS[section(p["id"])]} / {picker_base(p)}') for p in parameters]
    counts=Counter(name.casefold() for name in names)
    for index,name in enumerate(names):
        if counts[name.casefold()]>1:
            suffix=f' #{index}'
            names[index]=_limit(name,31-len(suffix))+suffix
    assert len({name.casefold() for name in names})==len(names)
    return names


def sort_key(index,parameters,names):
    return section(parameters[index]['id']),names[index].casefold(),index
