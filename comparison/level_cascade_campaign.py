#!/usr/bin/env python3
"""Virion-only acquired-preset level screen using DSP Lab execution/metrics.

Original simple note exercise; no music, fits, gain normalization or device I/O.
Read-only original corpus and firmware; each case's WAVs are disposable.
"""
import argparse,io,json,platform,subprocess,tarfile
from pathlib import Path
import numpy as np
from dsp_lab.provenance import sha256,toolchain,write_json
from dsp_lab.workspace import audio_workspace,run_case
from dsp_lab.waveform import read_wav,stats,compare
from bank import decode_single
from osc_filter_ablation import OVERRIDES,MATRIX
from source_isolation import FIXED
from osc_filter_ablation import current_single,encode
from calibrate_reference import calibrate,frequency
from reference_diagnostics import check_reference_log

ROOT=Path(__file__).resolve().parents[1]
PIN='7fdcc3e4ae6e773a8223a68c13a86b2e2f5671ad'
REV='86c8168175c1c34a732f7e26135c4bc843c6597f'
RATE,BLOCK,ENTRY,RELEASE,FRAMES=48000,256,65536,196608,262144
WINDOW=(98304,196608)
RESOURCE_NAMES=('ti2-oscillators.tables','ti2-waves.t2w','ti2-envelope.tables','ti2-filter.tables','ti2-arpeggiator.patterns','classic-waveforms.vcw','ti-wavetables.vwt','ti2-effect-presets.tables')

def retain_canonical(folder,identity,message):
    folder.mkdir(parents=True,exist_ok=True)
    if Path(identity).name!=identity:raise ValueError('Fixture ID must be a file name')
    target=folder/(identity+'.syx')
    if target.exists() and target.read_bytes()!=message:raise ValueError('Canonical fixture conflict; never overwrite different controls')
    if not target.exists():target.write_bytes(message)
    return {'path':str(target.resolve()),'sha256':sha256(target),'bytes':target.stat().st_size,
            'retention':'Explicit private canonical-control regression fixture; not audio and not for publication'}

def stock_receipts(folder):
    result={}
    for batch in sorted(folder.glob('baseline-*')):
        for path in batch.glob('*.json'):
            if path.name in ('calibration.json','protocol.json'):continue
            row=json.loads(path.read_text())
            if row.get('status')!='measured' or row.get('arm','stock')!='stock':continue
            if row['id'] in result:raise ValueError('Ambiguous duplicate baseline occurrence')
            result[row['id']]=(path,row)
    return result

def execute(command,log,*,cwd=None):
    with log.open('w') as output:
        if cwd is None:
            result=run_case(list(map(str,command)),stdout=output,stderr=output,timeout=180,check=False)
        else:
            result=subprocess.run(list(map(str,command)),stdout=output,stderr=output,cwd=cwd,timeout=180,check=False)
    if result.returncode:raise RuntimeError(f'exit{result.returncode}: '+log.read_text(errors='replace')[-1800:])

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--manifest',type=Path,default=ROOT/'private/level-parity-100/manifest.json')
    ap.add_argument('--phaser-resource',type=Path,help='Explicit optional private Phaser v2 cohort')
    ap.add_argument('--analog-boost-resource',type=Path,help='Explicit optional research Analog Boost cohort')
    ap.add_argument('--output',type=Path,required=True);ap.add_argument('--start',type=int,default=0);ap.add_argument('--count',type=int,default=12)
    ap.add_argument('--reference-golden',type=Path,default=Path('/Users/cnolet/Documents/New project 2/virion-mpc/private/edm-source-parity-20261220/reference'))
    ap.add_argument('--firmware',type=Path,default=Path('/Users/cnolet/Documents/New project 2/virion-mpc/private/ostirus/Access Virus TI.bin'))
    ap.add_argument('--content',type=Path,default=ROOT.parent/'virion-edm-round6-effects/mpc/Virion/Content')
    ap.add_argument('--id',action='append',default=[],help='Exact manifest occurrence ID; repeat for a declared subset')
    ap.add_argument('--control',action='append',default=[],metavar='RAW=VALUE',help='Explicit canonical TI2 control intervention')
    ap.add_argument('--canonical-input',action='store_true',help='Use fresh original-upgraded canonical program as reference input')
    ap.add_argument('--saturation-distortion-matrix',action='store_true',help='Four explicit canonical arms: stock, raw49Off, raw228Off, bothOff')
    ap.add_argument('--reverb-cascade-matrix',action='store_true',help='Stock/room-off/room-only/dry with explicit flat-EQ controls; stock Unison retained')
    ap.add_argument('--stereo-input-matrix',action='store_true',help='Dry flat-EQ stock/fixed-phase/singleton/zero-detune/zero-spread controls, with supplemental mono/side levels')
    ap.add_argument('--tape-send-matrix',action='store_true',help='Tape-clocked isolated dry/send law at six literal mix values; supplemental first2048 onset stats')
    ap.add_argument('--quiet-arp-matrix',action='store_true',help='Stock/ARP-off/flat-FX/combined/flat amplitude-gate controls for quiet rhythmic presets')
    ap.add_argument('--tape-rail-matrix',action='store_true',help='Stock/Delay-off/flat-EQ/dry-flat controls for Tape dry-law clipping cascades')
    ap.add_argument('--eq-modulation-law',action='store_true',help='Velocity127 +16 raw-unit EQ destination controls versus literal static targets')
    ap.add_argument('--eq-modulation-target-step',type=int,choices=(16,32),default=16,help='Explicit direct-target hypothesis for the EQ modulation law; old sixteen-step arms remain separately reproducible')
    ap.add_argument('--rumble-output-volume-matrix',action='store_true',help='Dry no-saturation 3RD RUMBLE at six literal Patch Volume controls')
    ap.add_argument('--rumble-source-matrix',action='store_true',help='3RD RUMBLE causal source/Unison/saturation controls; matched original full readback')
    ap.add_argument('--lfo-index',type=int,choices=(0,1),default=0)
    ap.add_argument('--lfo-follow-rate',type=int,choices=range(128),default=100)
    ap.add_argument('--lfo-follow-transposes',type=int,nargs='+',choices=range(128),default=[64,52])
    ap.add_argument('--lfo-keyfollow-law',action='store_true',help='LFO1 pan clock, raw100, KeyFollow0/52/127 crossed with Transpose0/-12 at the declared played note')
    ap.add_argument('--lfo-rate-values',type=int,nargs='+',choices=range(128),default=[100,127])
    ap.add_argument('--lfo-rate-law',action='store_true',help='MeasureClassicLFO1clockfromTIpanraw100/127')
    ap.add_argument('--wave-index-law',action='store_true',help='SoloadvancedOSC2:fullvelocityindexdepth16vsdirectshape36/52')
    ap.add_argument('--matrix-leg-isolation',action='store_true',help='AllFXoff/singleton; individually neutralizeeachSkyroutegroup')
    ap.add_argument('--balance-law',action='store_true',help='SplitFilterBalance: fullvelocitydepth16 vsdirectraw80/96')
    ap.add_argument('--velocity',type=int,choices=range(1,128),default=100)
    ap.add_argument('--modulation-isolation-matrix',action='store_true',help='AllFXoff/singleton; matrix anddedicatedLFO independent neutralization')
    ap.add_argument('--remaining-wet-matrix',action='store_true',help='Neutral Character/Bank/Reverb andsingleton; remainingChorus/Delay controls')
    ap.add_argument('--source-filter-matrix',action='store_true',help='Neutral modulation and singleton; soloOSC2/F2 cutoff/keytrack controls, soloOSC1 control')
    ap.add_argument('--single-note',type=int,choices=range(128),default=None,help='Explicit one-note source exercise instead of stock chord')
    ap.add_argument('--filter-isolation-matrix',action='store_true',help='Neutral FX/singleton; independently open first/second filters')
    ap.add_argument('--reducer-zero-matrix',action='store_true',help='Authored neutral source, Off/new reducers at Drive zero')
    ap.add_argument('--zero-drive-selectors',type=int,nargs='+',choices=range(26),default=[0,18,19],
                    help='Explicit distortion selectors for the neutral zero-Drive null contrast')
    ap.add_argument('--zero-drive-high-cut',type=int,choices=range(128),default=127,
                    help='Explicit original High Cut for the zero-Drive contrast')
    ap.add_argument('--unison-law',action='store_true',help='Authored source controls, phase0/1 and Unison1/2/4/6; fixed volume64, detune127')
    ap.add_argument('--quiet-voice-matrix',action='store_true',help='Four dry neutral-FX arms: stock/singleton/open filters/both')
    ap.add_argument('--individual-fx-matrix',action='store_true',help='Stock and all-effects-off plus independently retained authored wet modules')
    ap.add_argument('--quiet-stage-matrix',action='store_true',help='Dry/Character/FilterBank four-arm isolation, Reverb disabled identically')
    ap.add_argument('--character-distortion-matrix',action='store_true',help='Four canonical arms: stock, Character neutral(raw282=0/raw225=0), raw228Off, both neutral')
    ap.add_argument('--native-added-header',action='append',default=[],metavar='include/virion/FILE.hpp=/absolute/header.hpp',help='Explicit new direct native header, frozen and hashed with overlays')
    ap.add_argument('--native-overlay',action='append',default=[],metavar='include/virion/FILE.hpp=/absolute/candidate.hpp',
                    help='Explicit candidate native header copied only into the owned frozen-source export')
    ap.add_argument('--canonical-fixtures',type=Path,help='Explicitly retain private canonical512control fixtures here (no audio)')
    ap.add_argument('--recover-canonical-only',action='store_true',help='Re-readback old source, require existing baseline canonicalSHA, retain fixture; no preset audio rerun')
    ap.add_argument('--native-replay',action='store_true',help='Replay retained canonical fixtures, compare native metrics to original baseline scalars; no spectral claim')
    ap.add_argument('--baseline-root',type=Path,default=ROOT/'private/level-parity-100')
    args=ap.parse_args()
    # DSP Lab run_case deliberately owns each subprocess working directory.
    # Resolve caller-relative paths before entering those workspaces.
    for field in ('manifest','output','reference_golden','firmware','content','baseline_root','canonical_fixtures','phaser_resource','analog_boost_resource'):
        path=getattr(args,field)
        if path is not None:setattr(args,field,path.resolve())
    args.output.mkdir(parents=True,exist_ok=False)
    assert subprocess.check_output(['git','rev-parse','HEAD'],cwd=ROOT,text=True).strip()==REV
    manifest=json.loads(args.manifest.read_text());selected=manifest['presets'][args.start:args.start+args.count]
    if args.id:
        requested=set(args.id);selected=[p for p in manifest['presets'] if p['id'] in requested]
        if {p['id'] for p in selected}!=requested:raise ValueError('Unknown manifest ID')
    controls={}
    for item in args.control:
        index,value=map(int,item.split('='));assert 0<=index<512 and 0<=value<=127
        controls[index]=value
    if sum((args.reverb_cascade_matrix,args.rumble_output_volume_matrix,args.rumble_source_matrix,args.lfo_keyfollow_law,args.individual_fx_matrix,args.saturation_distortion_matrix,args.character_distortion_matrix,args.quiet_stage_matrix,args.quiet_voice_matrix,args.unison_law,args.reducer_zero_matrix,args.filter_isolation_matrix,args.source_filter_matrix,args.remaining_wet_matrix,args.modulation_isolation_matrix,args.balance_law,args.matrix_leg_isolation,args.wave_index_law,args.lfo_rate_law))>1:raise ValueError('Choose one causal matrix')
    if (args.lfo_keyfollow_law or args.individual_fx_matrix or args.saturation_distortion_matrix or args.character_distortion_matrix or args.quiet_stage_matrix or args.quiet_voice_matrix or args.unison_law or args.reducer_zero_matrix or args.filter_isolation_matrix or args.source_filter_matrix or args.remaining_wet_matrix or args.modulation_isolation_matrix or args.balance_law or args.matrix_leg_isolation or args.wave_index_law or args.lfo_rate_law) and controls:raise ValueError('Matrix uses only its four predeclared arms; do not add controls')
    if args.recover_canonical_only and args.native_replay:raise ValueError('Choose recovery or native replay')
    if args.recover_canonical_only or args.native_replay:
        if args.canonical_fixtures is None or controls or args.saturation_distortion_matrix or args.character_distortion_matrix or args.canonical_input:
            raise ValueError('Recovery/replay requires explicit fixtures and unchanged stock controls')
    baselines=stock_receipts(args.baseline_root) if args.recover_canonical_only or args.native_replay else {}
    neutral={258:0,282:0,225:0,275:0}
    opened={40:127,41:127,42:0,43:0,44:0,45:0,46:64,47:64,160:0}
    source_neutral={k:v for k,v in OVERRIDES.items() if k not in range(59,64)}|{504:0,33:127,34:0,37:0,169:0,27:0,28:0}
    matrix_neutral={k:OVERRIDES[k] for leg in MATRIX for k in leg}
    dedicated_neutral={k:64 for k in list(range(74,79))+list(range(86,91))}|{207:0,208:64,209:0,210:64}
    all_fx_off=neutral|{504:0,103:0,104:0,112:0,113:0,213:0}
    arms=([(f'lfo-follow-k{follow}-t{transpose}',OVERRIDES|FIXED|{67+12*args.lfo_index:args.lfo_follow_rate,68+12*args.lfo_index:0,69+12*args.lfo_index:0,70+12*args.lfo_index:0,71+12*args.lfo_index:64,72+12*args.lfo_index:follow,73+12*args.lfo_index:1,93:transpose,146+args.lfo_index:0,192:21+args.lfo_index,193:3,194:80}) for follow in (0,52,127) for transpose in args.lfo_follow_transposes] if args.lfo_keyfollow_law else [(name,{k:v for k,v in (all_fx_off|{228:0}).items() if k not in keep}) for name,keep in [('all-fx-off',set()),('distortion-only',{228}),('chorus-only',{103,104}),('delay-only',{112,113}),('reverb-only',{258}),('bank-only',{275}),('character-only',{282,225})]] if args.individual_fx_matrix else [(f'lfo-rate-{rate}',OVERRIDES|FIXED|{67:rate,68:0,69:0,70:0,71:64,72:0,73:1,146:0,192:21,193:3,194:80}) for rate in args.lfo_rate_values] if args.lfo_rate_law else [(name,source_neutral|{22:20,41:127,43:0,45:0,47:64,160:0,163:1}|edit) for name,edit in [('wave-index-base',{}),('wave-index-velocity16',{192:24,193:74,194:80}),('wave-index-direct36',{22:36}),('wave-index-direct52',{22:52})]] if args.wave_index_law else [(name,all_fx_off|edit) for name,edit in [('matrix-stock',{}),('balance-route-off',{194:64}),('controller2-route-off',{195:0}),('controller15-route-off',{200:0}),('lfo3-cutoff-route-off',{231:0}),('lfo1-wave-route-off',{234:0})]] if args.matrix_leg_isolation else [(name,OVERRIDES|FIXED|{53:3,17:0,19:12,48:64,506:127}|edit) for name,edit in [('balance-base',{}),('balance-velocity16',{192:24,193:32,194:80}),('balance-direct80',{48:80}),('balance-direct96',{48:96})]] if args.balance_law else [(name,all_fx_off|edit) for name,edit in [('modulation-stock',{}),('matrix-off',matrix_neutral),('dedicated-lfo-off',dedicated_neutral),('both-mod-off',matrix_neutral|dedicated_neutral)]] if args.modulation_isolation_matrix else [(name,neutral|{504:0}|edit) for name,edit in [('remaining-wet-stock',{}),('remaining-chorus-off',{103:0,104:0}),('remaining-delay-off',{112:0,113:0}),('remaining-wet-off',{103:0,104:0,112:0,113:0,213:0})]] if args.remaining_wet_matrix else [(name,source_neutral|edit) for name,edit in [('source2-filter2-stock',{}),('source2-filter2-open',{41:127,43:0,45:0,47:64,160:0}),('source2-filter2-no-track',{47:64}),('source1-filter1-open',{33:0,40:127,42:0,44:0,46:64})]] if args.source_filter_matrix else [(name,neutral|{504:0}|edit) for name,edit in [('filters-stock',{}),('filter1-open',{40:127,42:0,44:0,46:64}),('filter2-open',{41:127,43:0,45:0,47:64,160:0}),('filters-open',opened)]] if args.filter_isolation_matrix else [(f'reducer-zero-k{kind}',OVERRIDES|FIXED|{17:64,91:64,163:1,228:kind,229:0,328:127,330:64,327:args.zero_drive_high_cut}) for kind in args.zero_drive_selectors] if args.reducer_zero_matrix else [(f'unison-p{phase}-u{count+1}',OVERRIDES|FIXED|{17:64,91:64,163:phase,504:count,505:127,506:127}) for phase in (0,1) for count in (0,1,3,5)] if args.unison_law else [(name,neutral|edit) for name,edit in [('neutral-voice',{}),('neutral-singleton',{504:0}),('neutral-open-filters',opened),('neutral-singleton-open',opened|{504:0})]] if args.quiet_voice_matrix else [('dry-stock',{258:0}),('dry-character-neutral',{258:0,282:0,225:0}),('dry-bank-off',{258:0,275:0}),('dry-both-neutral',{258:0,282:0,225:0,275:0})] if args.quiet_stage_matrix else [('canonical-stock',{}),('voice-saturation-off',{49:0}),('distortion-off',{228:0}),('both-off',{49:0,228:0})]
          if args.saturation_distortion_matrix else
          [('canonical-stock',{}),('character-neutral',{282:0,225:0}),('distortion-off',{228:0}),('both-neutral',{282:0,225:0,228:0})]
          if args.character_distortion_matrix else [('canonical-controls' if controls or args.canonical_input else 'stock',controls)])
    if args.rumble_source_matrix:
        if controls or args.native_replay or args.recover_canonical_only:
            raise ValueError('Rumble matrix requires matched fresh original controls')
        dry={258:0,282:0,225:0,275:0,103:0,104:0,112:0,113:0,213:0,228:0}
        arms=[('stock',{}),('dry',dry),('dry-singleton',dry|{504:0}),
              ('dry-no-noise',dry|{37:0}),('dry-no-sub',dry|{34:0}),
              ('dry-no-osc3',dry|{28:0}),('dry-no-saturation',dry|{49:0}),
              ('dry-singleton-no-noise',dry|{504:0,37:0}),
              ('dry-singleton-no-saturation',dry|{504:0,49:0}),
              ('dry-no-noise-no-saturation',dry|{37:0,49:0}),
              ('dry-open-filters',dry|opened),
              ('dry-open-no-saturation',dry|opened|{49:0})]
    if args.rumble_output_volume_matrix:
        if controls or args.native_replay or args.recover_canonical_only:
            raise ValueError('Volume matrix requires fresh matched controls')
        dry={258:0,282:0,225:0,275:0,103:0,104:0,112:0,113:0,213:0,228:0,49:0}
        arms=[(f'dry-nosat-volume{v}',dry|{91:v}) for v in (0,64,83,100,123,127)]
    if args.reverb_cascade_matrix:
        if controls or args.native_replay or args.recover_canonical_only:
            raise ValueError('Reverb cascade matrix requires matched fresh controls')
        before_room_off={282:0,225:0,275:0,103:0,104:0,112:0,113:0,213:0,228:0}
        eq_flat={220:64,223:64,224:64}
        arms=[('stock',{}),('room-off',{258:0}),('room-only-with-authored-eq',before_room_off),
              ('room-only-flat-eq',before_room_off|eq_flat),
              ('dry-flat-eq',before_room_off|eq_flat|{258:0}),('room-off-flat-eq',eq_flat|{258:0})]
    if args.stereo_input_matrix:
        other_matrices=[v for k,v in vars(args).items() if (k.endswith('_matrix') or k.endswith('_law')) and k!='stereo_input_matrix']
        if controls or any(other_matrices) or args.native_replay or args.recover_canonical_only:
            raise ValueError('Stereo matrix requires fresh matched original controls and no other interventions')
        dry={258:0,282:0,225:0,275:0,103:0,104:0,112:0,113:0,213:0,228:0,220:64,223:64,224:64}
        arms=[(name,dry|edit) for name,edit in [('dry-stock',{}),('dry-fixed-phase',{163:1}),
              ('dry-singleton',{504:0}),('dry-zero-detune',{505:0}),('dry-zero-spread',{506:0})]]
    if args.tape_send_matrix:
        other_matrices=[v for k,v in vars(args).items() if (k.endswith('_matrix') or k.endswith('_law')) and k!='tape_send_matrix']
        if controls or any(other_matrices) or args.native_replay or args.recover_canonical_only:
            raise ValueError('Tape matrix requires fresh matched original controls and no other interventions')
        neutral={258:0,282:0,225:0,275:0,103:0,104:0,213:0,228:0,220:64,223:64,224:64,266:1,269:4,270:3}
        arms=[(f'tape-mix{mix}',neutral|{113:mix}) for mix in (0,32,64,72,96,127)]
    if args.quiet_arp_matrix:
        other_matrices=[v for k,v in vars(args).items() if (k.endswith('_matrix') or k.endswith('_law')) and k!='quiet_arp_matrix']
        if controls or any(other_matrices) or args.native_replay or args.recover_canonical_only:
            raise ValueError('Quiet ARP matrix requires fresh matched original controls and no other interventions')
        dry={258:0,282:0,225:0,275:0,103:0,104:0,112:0,113:0,213:0,228:0,220:64,223:64,224:64}
        arp={143:0};gate={59:0,60:0,61:127,62:64,63:0}
        arms=[('stock',{}),('arp-off',arp),('dry-flat-eq',dry),('arp-off-dry-flat-eq',arp|dry),
              ('flat-amp-dry',dry|gate),('arp-off-flat-amp-dry',arp|dry|gate)]
    if args.tape_rail_matrix:
        other_matrices=[v for k,v in vars(args).items() if (k.endswith('_matrix') or k.endswith('_law')) and k!='tape_rail_matrix']
        if controls or any(other_matrices) or args.native_replay or args.recover_canonical_only:
            raise ValueError('Tape rail matrix requires fresh matched original controls')
        eq={220:64,223:64,224:64}
        dry={258:0,282:0,225:0,275:0,103:0,104:0,112:0,113:0,213:0,228:0}
        arms=[('stock',{}),('delay-off',{113:0}),('flat-eq',eq),('dry-flat-eq',dry|eq)]
    if args.eq_modulation_law:
        other_matrices=[v for k,v in vars(args).items() if (k.endswith('_matrix') or k.endswith('_law')) and k!='eq_modulation_law']
        if controls or any(other_matrices) or args.native_replay or args.recover_canonical_only or args.velocity!=127:
            raise ValueError('EQ modulation law requires fresh velocity127 controls and no other interventions')
        base=OVERRIDES|FIXED|{143:0,17:64,33:0,286:0,91:64,163:1,220:80,221:64,222:64,223:64,224:64}
        arms=[('eq-base',base)]
        for destination,parameter,start in [(117,220,80),(118,221,64),(119,222,64)]:
            arms += [(f'eq-d{destination}-velocity16',base|{192:24,193:destination,194:80}),
                     (f'eq-d{destination}-direct',base|{parameter:start+args.eq_modulation_target_step})]
    notes=[48,55,60] if args.single_note is None else [args.single_note]
    protocol={'source_revision':REV,'manifest_sha256':sha256(args.manifest),'recipe_sha256':sha256(Path(__file__)),
       'source_reference_sha256':sha256(ROOT/'comparison/reference/render.cpp'),'dsp_lab_tools':toolchain(),'native_header_pin':PIN,
       'reference_golden_sha256':sha256(args.reference_golden),'firmware_sha256':sha256(args.firmware),
       'resources':{name:sha256(args.content/name) for name in RESOURCE_NAMES},
       'optional_resources':{name:sha256(path) for name,path in [('phaser',args.phaser_resource),('analog_boost',args.analog_boost_resource)] if path is not None},'sample_rate':RATE,'block':BLOCK,'frames':FRAMES,
       'note_on':ENTRY,'note_off':RELEASE,'notes':notes,'velocity':args.velocity,'held_window':WINDOW,
       'policy':'Stock authored program; original upgrades; native consumes live current-program readback; shared-Unison-filter1; explicit storedtempo; full-buffer offset0/no fitting/normalization. Internal Engine, no MPC/SRC/GUI.',
       'priority_rules':'Exploratory only: abs held native level below-48dBFS or native-reference RMS below-12dB; any native clippedsamples beyond reference. No automatic fix/promotion.',
       'arms':arms,'canonical_input':args.eq_modulation_law or args.tape_rail_matrix or args.quiet_arp_matrix or args.tape_send_matrix or args.stereo_input_matrix or args.reverb_cascade_matrix or args.rumble_output_volume_matrix or args.rumble_source_matrix or args.lfo_keyfollow_law or args.individual_fx_matrix or args.canonical_input or args.saturation_distortion_matrix or args.character_distortion_matrix or args.quiet_stage_matrix or args.quiet_voice_matrix or args.unison_law or args.reducer_zero_matrix or args.filter_isolation_matrix or args.source_filter_matrix or args.remaining_wet_matrix or args.modulation_isolation_matrix or args.balance_law or args.matrix_leg_isolation or args.wave_index_law or args.lfo_rate_law or bool(controls),
       'clipped_sample_threshold':1-2**-15,'native_overlay_requests':args.native_overlay,'native_added_header_requests':args.native_added_header,'native_overlays':[],
       'reference_repeat_coverage':'First case of each invocation only; other cases have initial/final512readback and zero-fault gates but are not independently repeat-qualified.',
       'canonical_fixture_directory':str(args.canonical_fixtures.resolve()) if args.canonical_fixtures else None,
       'recover_canonical_only':args.recover_canonical_only,'native_replay':args.native_replay,
       'completed':[],'failed':[],'status':'running'}
    assert protocol['reference_golden_sha256']=='39aef029f2a8236eb36adc5ea338dba6b5a09302f6662f31cc2a3f4d915bd58d'
    assert protocol['firmware_sha256']=='8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a'
    scratch=None
    try:
      with audio_workspace() as work:
        scratch=work
        # Existing maintained reference build recipe; only paths are redirected.
        prior=json.loads((ROOT.parent/'virion-poly-glide-banks/private/preset-control-semantics/reference-readback-cli.json').read_text())
        compile_args=prior['compile_argv'][:];compile_args[compile_args.index('-o')+1]=str(work/'reference.o');compile_args[compile_args.index('-c')+1]=str(ROOT/'comparison/reference/render.cpp')
        execute(compile_args,work/'compile-reference.log')
        link_args=[str(work/'reference.o') if str(arg).endswith('/reference.o') else str(arg) for arg in prior['link_argv']];link_args[link_args.index('-o')+1]=str(work/'reference')
        execute(link_args,work/'link-reference.log',cwd=Path('/Users/cnolet/Documents/New project 2/virion-mpc/build/reference'))
        reference=work/'reference';protocol['reference_binary_sha256']=sha256(reference)
        try:
            cal=calibrate(reference,args.firmware,work/'calibration',require_mmu=True)
        except Exception:
            protocol['calibration_failure_logs']={p.name:p.read_text(errors='replace')[:12000] for p in (work/'calibration').glob('*.log')}
            raise
        write_json(args.output/'calibration.json',cal)
        execute([args.reference_golden,'render',args.firmware,work/'calibration/sine.syx',work/'calibration/events-48000.tsv',RATE,RATE*3,BLOCK,work/'golden.wav'],work/'golden.log')
        _,golden=read_wav(work/'golden.wav');_,fresh=read_wav(work/'calibration/sine-48000.wav')
        protocol['golden_diagnostics']=check_reference_log(work/'golden.log',require_mmu=True)
        protocol['readback_adapter_golden_pcm_exact']=bool(np.array_equal(golden,fresh));assert protocol['readback_adapter_golden_pcm_exact']
        # Freeze source/header closure in owned workspace; no shared files altered.
        source=work/'native-source';source.mkdir()
        archive=subprocess.check_output(['git','archive',REV,'include','scripts/render_sequence.cpp','scripts/patch_files.hpp'],cwd=ROOT)
        with tarfile.open(fileobj=io.BytesIO(archive)) as tar:tar.extractall(source,filter='data')
        overlaid=set()
        for request,added in [(r,False) for r in args.native_overlay]+[(r,True) for r in args.native_added_header]:
            relative,candidate=request.split('=',1);relative=Path(relative);candidate=Path(candidate)
            if len(relative.parts)!=3 or relative.parts[:2]!=('include','virion') or relative.suffix!='.hpp' or relative.name in ('','.','..'):
                raise ValueError('Native overlays must name a direct include/virion/*.hpp header')
            if not candidate.is_absolute() or not candidate.is_file():raise ValueError('Native overlay source must be an existing absolute file')
            destination=source/relative
            if destination.is_file()==added or str(relative) in overlaid:raise ValueError('Overlay must replace exactly one existing header; added-header must name exactly one absent header')
            original_sha=None if added else sha256(destination);candidate_sha=sha256(candidate);destination.write_bytes(candidate.read_bytes())
            protocol['native_overlays'].append({'target':str(relative),'candidate_source':str(candidate),'baseline_sha256':original_sha,'candidate_sha256':candidate_sha,'bytes':destination.stat().st_size})
            overlaid.add(str(relative))
        render_source=source/'scripts/render_sequence.cpp';text=render_source.read_text();needle='virion::Engine engine(static_cast<double>(rate));';assert text.count(needle)==1
        render_source.write_text(text.replace(needle,needle+'\n        if(!engine.setSharedUnisonFilter(true))throw std::runtime_error("Shared filter failed");'))
        headers=work/'headers';headers.mkdir();archive=subprocess.check_output(['git','archive',PIN+':src/dsp_lab/include'],cwd=ROOT.parent/'dsp-lab-thread-placement')
        with tarfile.open(fileobj=io.BytesIO(archive)) as tar:tar.extractall(headers,filter='data')
        command=['c++','-std=c++17','-O2','-I'+str(source/'include'),'-I'+str(headers)]
        if platform.system()=='Darwin':command+=['-isystem',subprocess.check_output(['xcrun','--show-sdk-path'],text=True).strip()+'/usr/include/c++/v1']
        command += [str(render_source),'-o',str(work/'native')];execute(command,work/'compile-native.log');protocol['native_binary_sha256']=sha256(work/'native')
        events=''.join(f'{ENTRY} note_on {n} {args.velocity}\n' for n in notes)+''.join(f'{RELEASE} note_off {n} 0\n' for n in notes)
        def native_render(canonical,tape,case,raw):
            options=[args.content/n for n in ('ti2-arpeggiator.patterns','ti-wavetables.vwt','classic-waveforms.vcw')]
            for flag,name in [('oscillators','ti2-oscillators.tables'),('waves','ti2-waves.t2w'),('envelopes','ti2-envelope.tables'),('filters','ti2-filter.tables'),('effects','ti2-effect-presets.tables')]:options+=['--ti2-'+flag,args.content/name]
            for flag,path in [('phaser',args.phaser_resource),('analog-boost',args.analog_boost_resource)]:
                if path is not None:options+=['--ti2-'+flag,path]
            command=[work/'native',case/'native.wav',canonical,tape,RATE,FRAMES,BLOCK,*options,'--tempo',63+raw[144],'--ti2-classic-keyfollow',1]
            execute(command,case/'native.log');rate,native=read_wav(case/'native.wav')
            if 'ROOM active' in (case/'native.log').read_text():receipt['native_room_diagnostic']=(case/'native.log').read_text()[-2000:]
            assert rate==RATE and native.shape==(FRAMES,2) and np.isfinite(native).all()
            return native
        canonical_inputs={}
        eq_target_windows={}
        for offset,(preset,arm,edits) in enumerate((p,a,e) for p in selected for a,e in arms):
          case_id=preset['id']+('---'+arm if arm!='stock' else '');receipt={'id':case_id,'preset_id':preset['id'],'arm':arm,'edits':edits,'name':preset['name'],'group':preset['source_group'],'source_sha256':preset['source_sha256'],'status':'starting'}
          if args.recover_canonical_only or args.native_replay:
            try:
              with audio_workspace() as case:
                baseline_path,baseline=baselines[preset['id']]
                if baseline['source_sha256']!=preset['source_sha256']:raise ValueError('Baseline source differs')
                receipt.update(baseline_receipt=str(baseline_path),baseline_receipt_sha256=sha256(baseline_path),canonical_sha256=baseline['canonical_sha256'])
                if args.recover_canonical_only:
                    original=Path(preset['path']);assert sha256(original)==preset['source_sha256']
                    execute([reference,'readback',args.firmware,original,RATE,case/'recovered.syx'],case/'recover.log')
                    receipt['recovery_diagnostics']=check_reference_log(case/'recover.log',require_mmu=True)
                    message=current_single((case/'recovered.syx').read_bytes(),preset['name']);check=case/'canonical.syx';check.write_bytes(message)
                    if sha256(check)!=baseline['canonical_sha256']:raise ValueError('Recovered current-program bytes differ from baseline canonicalSHA')
                    receipt['canonical_fixture']=retain_canonical(args.canonical_fixtures,preset['id'],message);receipt['status']='canonical_recovered_without_preset_audio'
                else:
                    canonical=args.canonical_fixtures/(preset['id']+'.syx')
                    if sha256(canonical)!=baseline['canonical_sha256']:raise ValueError('Fixture differs from baseline canonicalSHA')
                    _,raw=decode_single(canonical.read_bytes());tape=case/'events.tsv';tape.write_text(events)
                    if sha256(tape)!=baseline['events_sha256']:raise ValueError('Replay event tape differs')
                    native=native_render(canonical,tape,case,raw)
                    receipt.update(status='native_replay_measured',native=stats(native),native_held=stats(native[slice(*WINDOW)]),
                        reference=baseline['reference'],reference_held=baseline['reference_held'],native_baseline=baseline['native'],native_baseline_held=baseline['native_held'],
                        native_pcm_sha256=sha256(case/'native.wav'),reference_pcm_sha256=baseline['reference_pcm_sha256'],comparison_scope='Fresh native versus retained original scalar levels/rails/DC only; no spectral or full-buffer difference claim')
                protocol['completed'].append(case_id)
            except Exception as error:
                receipt.update(status='failed',error=str(error));protocol['failed'].append(case_id)
            receipt['audio_retained']=False;receipt['case_workspace_removed']=not case.exists();write_json(args.output/(case_id+'.json'),receipt);write_json(args.output/'protocol.json',protocol);print(case_id,preset['name'],receipt['status'],flush=True)
            continue
          try:
            with audio_workspace() as case:
              tape=case/'events.tsv';tape.write_text(events);receipt['events_sha256']=sha256(tape)
              original=Path(preset['path']);assert sha256(original)==preset['source_sha256']
              reference_input=original;target=None
              if protocol['canonical_input']:
                if preset['id'] not in canonical_inputs:
                    execute([reference,'readback',args.firmware,original,RATE,case/'upgrade.syx'],case/'upgrade.log')
                    receipt['upgrade_diagnostics']=check_reference_log(case/'upgrade.log',require_mmu=True)
                    canonical_inputs[preset['id']]=current_single((case/'upgrade.syx').read_bytes(),preset['name'])
                message=canonical_inputs[preset['id']];_,target=decode_single(message);target=bytearray(target)
                for index,value in edits.items():target[index]=value
                reference_input=case/'reference-input.syx';reference_input.write_bytes(encode(target,message));receipt['reference_input_sha256']=sha256(reference_input)
              command=[reference,'render',args.firmware,reference_input,tape,RATE,FRAMES,BLOCK,case/'reference.wav',case/'initial.syx',case/'final.syx']
              execute(command,case/'reference.log');receipt['reference_diagnostics']=check_reference_log(case/'reference.log',require_mmu=True)
              initial=current_single((case/'initial.syx').read_bytes(),preset['name']);final=current_single((case/'final.syx').read_bytes(),preset['name']);_,raw=decode_single(initial);_,end=decode_single(final)
              mismatches=[i for i,(a,b) in enumerate(zip(raw,end)) if a!=b];receipt['initial_final_readback_mismatches']=mismatches
              if mismatches:raise RuntimeError('Original canonical512controls changed without program setters')
              if target is not None:
                receipt['target_readback_mismatches']=[i for i,(a,b) in enumerate(zip(raw,target)) if a!=b]
                if receipt['target_readback_mismatches']:raise RuntimeError('Original full512readback differs from declared target')
              canonical=case/'canonical.syx';canonical.write_bytes(initial);receipt['canonical_sha256']=sha256(canonical);receipt['initial_readback_sha256']=sha256(case/'initial.syx');receipt['final_readback_sha256']=sha256(case/'final.syx');receipt['canonical_raw_version']=raw[0]
              if args.canonical_fixtures:receipt['canonical_fixture']=retain_canonical(args.canonical_fixtures,case_id,initial)
              native=native_render(canonical,tape,case,raw)
              rate,ref=read_wav(case/'reference.wav');assert rate==RATE and ref.shape==native.shape==(FRAMES,2)
              assert np.isfinite(ref).all() and np.isfinite(native).all()
              receipt.update(reference=stats(ref),native=stats(native),reference_held=stats(ref[slice(*WINDOW)]),native_held=stats(native[slice(*WINDOW)]),comparison=compare(ref,native,RATE),reference_pcm_sha256=sha256(case/'reference.wav'),native_pcm_sha256=sha256(case/'native.wav'),canonical_raw={str(i):raw[i] for i in (0,27,33,36,49,53,91,97,144,212,213,220,223,224,228,229,250,251,252,275,276,282,504,505,506,507)})
              if args.eq_modulation_law and arm!='eq-base':
                destination=arm.split('-')[1]
                key=(preset['id'],destination)
                if arm.endswith('velocity16'):
                    eq_target_windows[key]=(ref[slice(*WINDOW)].copy(),native[slice(*WINDOW)].copy())
                else:
                    previous=eq_target_windows.pop(key)
                    receipt['supplemental_static_target_comparison']={label:compare(a,b[slice(*WINDOW)],RATE)
                        for label,a,b in [('reference',previous[0],ref),('native',previous[1],native)]}
              if args.stereo_input_matrix:
                receipt['supplemental_stereo_input']={}
                for label,audio in [('reference',ref),('native',native)]:
                    held=audio[slice(*WINDOW)]
                    receipt['supplemental_stereo_input'][label]={}
                    for component,signal in [('mono',.5*(held[:,0]+held[:,1])),('side',.5*(held[:,0]-held[:,1]))]:
                        receipt['supplemental_stereo_input'][label][component]=stats(np.column_stack((signal,signal)))
              if args.tape_send_matrix:
                receipt['supplemental_pre_echo']={label:stats(audio[ENTRY:ENTRY+2048]) for label,audio in [('reference',ref),('native',native)]}
              if args.lfo_rate_law or args.lfo_keyfollow_law:
                receipt['pan_clock_observation']={}
                for label,audio in [('reference',ref),('native',native)]:
                    signal=audio[ENTRY+4096:RELEASE-4096];denominator=signal[:,0]+signal[:,1]
                    mask=np.abs(denominator)>1e-4
                    indices=np.flatnonzero(mask);ratio=(signal[mask,1]-signal[mask,0])/denominator[mask]
                    ratio=np.interp(np.arange(len(signal)),indices,ratio)
                    center=0x50c49c/8388608.;control=2*center*ratio/(1-(1-2*center)*np.abs(ratio))
                    receipt['pan_clock_observation'][label]=dict(frequency_hz=frequency(control,RATE),
                        valid_ratio_samples=len(indices),total_samples=len(signal),
                        control_every128=control[::128].tolist(),
                        scope='TIpanlawdemodulationforclockobservationonly;allprimaryaudiostatsunchanged;zerosumsinterpolated,nofittedgainordelay')
              if offset==0:
                execute([reference,'render',args.firmware,reference_input,tape,RATE,FRAMES,BLOCK,case/'repeat.wav',case/'repeat.syx'],case/'repeat.log');receipt['repeat_diagnostics']=check_reference_log(case/'repeat.log',require_mmu=True)
                _,repeat=read_wav(case/'repeat.wav');receipt['repeat_pcm_exact']=bool(np.array_equal(ref,repeat));repeat_raw=decode_single(current_single((case/'repeat.syx').read_bytes(),preset['name']))[1];receipt['repeat_full512_exact']=raw==repeat_raw
                assert receipt['repeat_pcm_exact'] and receipt['repeat_full512_exact']
              receipt['status']='measured';protocol['completed'].append(case_id)
          except Exception as error:
            receipt.update(status='failed',error=str(error));protocol['failed'].append(case_id)
          receipt['audio_retained']=False;receipt['case_workspace_removed']=not case.exists();write_json(args.output/(case_id+'.json'),receipt);write_json(args.output/'protocol.json',protocol);print(case_id,preset['name'],receipt['status'],flush=True)
        protocol['status']='complete' if not protocol['failed'] else 'complete_with_retained_failures'
    except Exception as error:
      protocol.update(status='failed_setup_or_run',error=str(error))
      if scratch is not None and scratch.exists():
        protocol['setup_logs']={p.name:p.read_text(errors='replace')[-4000:] for p in scratch.glob('*.log')}
      raise
    finally:
      protocol['scratch_removed']=scratch is not None and not scratch.exists();write_json(args.output/'protocol.json',protocol)
    return 2 if protocol['failed'] else 0

if __name__=='__main__':raise SystemExit(main())
