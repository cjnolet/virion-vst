"""Virion inspection recipe: reachable native-tab bindings and Q-Link owners.

This report distinguishes exact coordinates from enforced native DSP. Unknown
dispatchers and unqualified processors remain blockers, never inferred matches.
"""
from pathlib import Path
import argparse, collections, json, re, sys

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--byte-bindings',type=Path,required=True,
                    help='JSON emitted by dump_mpc_fields --ti2-byte-bindings')
parser.add_argument('--desktop-controls',type=Path,required=True,
                    help='JSON emitted by dump_mpc_fields --desktop-controls')
parser.add_argument('--output',type=Path,required=True)
parser.add_argument('--require-complete',action='store_true',
                    help='Fail when any mapping or interactive surface remains unqualified')
args=parser.parse_args()
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'mpc-skin/scripts'))
import mpc_graphics,mpc_source_panels,mpc_filter_panels

params=json.loads((root/'mpc/Virion/parameters.json').read_text())
aliases={v:k for k,v in mpc_graphics.native_mpc_parameter_aliases(params).items()}
for index in range(min(mpc_graphics.NATIVE_MPC_PARAMETER_LIMIT,len(params))):
    aliases.setdefault(index,index)
tui=json.loads((root/'mpc/Virion/skins/TUI.json').read_text())['pageData']
defs={d['key']:d['value'] for d in tui['componentDefinitions']['localComponentDefinitions']}
registry={d['id']:d for d in json.loads(args.byte_bindings.read_text())}
desktop=json.loads(args.desktop_controls.read_text())
desktop_storage=[p for p in desktop if p.get('legacy_storage_only')]
desktop=[p for p in desktop if not p.get('legacy_storage_only')]
uses=collections.defaultdict(list);types=collections.Counter();unresolved=[];unknown_aliases=[]
input_types={'Knob','Slider','Envelope','Button','XY','XYPad','ToggleButton','ComboBox'}

def resolve(handle,env):
    for _ in range(len(env)+1):
        parts=handle.split('/');n='/'.join(env.get(p,p) for p in parts)
        if n==handle:return n
        handle=n
    raise ValueError('Cyclic remapping: '+handle)

def record(handle,page,kind,path):
    matches=re.findall(r'\bParameter (\d+)\b',handle)
    if not matches and handle!='Invalid' and not handle.startswith('Fixed/'):
        unresolved.append(dict(page=page,type=kind,path=path,handle=handle))
    for match in matches:
        alias=int(match)
        if alias not in aliases:
            unknown_aliases.append(dict(alias=alias,page=page,path=path));continue
        uses[aliases[alias]].append(dict(page=page,type=kind,path=path,handle=handle))

def visit(definition,env,page,path,stack=()):
    for i,node in enumerate(definition.get('componentsData',[])):
        c=node['componentData'];kind=c['type'];name=c.get('name',str(i));loc=path+'/'+name
        scope=dict(env)
        scope.update({r['key']:resolve(r['value'],env) for r in node.get('handle remapping',{}).get('map',[])})
        if kind in defs:
            if kind in stack:raise ValueError('Recursive Virion definition '+kind)
            visit(defs[kind],scope,page,loc,stack+(kind,))
        else:
            types[kind]+=1
            if kind in input_types:
                for key,value in c.get('data',{}).items():
                    if isinstance(value,str) and (key=='handleName' or key.endswith('Handle')):
                        record(resolve(value,scope),page,kind,loc)

for tab in tui['tabs']:visit(tab['componentDefinition'],{},tab['tabName'],tab['tabName'])
qlinks=json.loads((root/'mpc/Virion/skins/Q-Links.json').read_text())
for page in qlinks['Screen Mode Q-Links']['map']:
    for key,alias in page['Q-Links'].items():
        if alias>=0:record('Parameter '+str(alias),f"Q-Link tab{page['Tab']}:{page['SubTab']}",'Q-Link',key)

routes={}
for route in [*mpc_source_panels.native_q_link_routes(),*mpc_filter_panels.native_q_link_routes()]:
    routes[route[0]]=dict(selector=route[1],targets=sorted({t[0] for t in route[3] if t}))

native_ids={p['id'] for p in params if 'nativeEnvelopeStage' in p or p.get('nativeAmplitudeVelocity') or 'nativePhaserAxis' in p or 'nativeEqualizerAxis' in p or 'nativeCharacterAxis' in p}
native_ids.update(['ti2Amplitude3','filterEnvelopeSlope','effects.characterType'])
non_ti={'gain':'legacy calibrated volume, original post-effects raw91 consumer not wired',
        'unisonPhaseSpread':'Virion oscillator decorrelation',
        'filterEnvelopeOctaves':'Virion shared envelope amount',
        'keyTracking':'Virion shared filter key tracking',
        'velocityToCutoff':'Virion shared velocity-to-cutoff amount',
        'effects.expanded':'Virion expanded effect topology'}
non_ti.update({'effects.'+name+'Enabled':'Virion software bypass, not an original TI2 parameter'
               for name in ('distortion','filterBank','character','eq','chorus','phaser','delay','reverb','atomizer')})
non_ti.update({'effects.atomizer'+name:'Virion synth-bus Atomizer extension, not the TI2 external-input processor'
               for name in ('Mode','Mix','Beats','Reverse','Freeze','Transpose','Gate')})


def status(identity):
    if identity in native_ids:return 'native_coordinate_and_processor_guard'
    if identity in non_ti:return 'legacy_or_virion_control'
    if identity in registry:return 'exact_coordinate_only_backend_not_qualified'
    return 'unverified'

rows=[]
for index,locations in sorted(uses.items()):
    p=params[index];identity=p['id']
    # The generator enforces visual.* as noneditable outputs. Keep those
    # occurrences separately instead of calling graph readouts sound controls.
    if identity.startswith('visual.') and p.get('readonly'):continue
    row=dict(id=identity,index=index,minimum=p['min'],maximum=p['max'],unit=p.get('unit',''),
             status=status(identity),locations=locations)
    if identity in registry:row['original_coordinate']=registry[identity]
    if identity in non_ti:row['reason']=non_ti[identity]
    if identity in routes:
        row['mode_dispatch']=routes[identity]
        row['target_statuses']={t:status(t) for t in routes[identity]['targets']}
    rows.append(row)

desktop_legacy={1:non_ti['gain'],48:non_ti['filterEnvelopeOctaves']}
desktop_legacy.update({identity:'Virion software bypass, not an original TI2 parameter'
                       for identity in range(90,96)})
for p in desktop:
    if p['native_enforced_ordinal']>=0:
        p['status']='native_coordinate_and_processor_guard'
    elif p.get('original_coordinate_ordinal',-1)>=0:
        p['status']='exact_coordinate_only_backend_not_qualified'
    elif p['id'] in desktop_legacy:
        p['status']='legacy_or_virion_control'
        p['reason']=desktop_legacy[p['id']]
    else:
        p['status']='unverified'

unreviewed_surfaces=['Callback semantics','Dynamic Soft Knob destinations',
                     'Interactive SDK component types outside the declared input set']
qualified=all(r['status']=='native_coordinate_and_processor_guard' for r in [*rows,*desktop])
report=dict(format=1,
    mapping_complete=qualified and not (unresolved or unknown_aliases or unreviewed_surfaces),
    scope='Reachable native-tab Knob/Slider/Envelope/Button-family handles and all published Q-Links; mode target unions included. This is not a certificate for callbacks, dynamic Soft Knob destinations, or unlisted interactive SDK types.',
    unreviewed_surfaces=unreviewed_surfaces,
    component_types=dict(types),unresolved_handles=unresolved,unknown_aliases=unknown_aliases,
    mpc=rows,desktop=desktop,retained_desktop_storage=desktop_storage,
    summary=dict(mpc_parameter_count=len(rows),mpc_status_counts=dict(collections.Counter(r['status'] for r in rows)),
                 desktop_count=len(desktop),desktop_status_counts=dict(collections.Counter(r['status'] for r in desktop))))
args.output.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report['summary'],indent=2))
print('unresolved handles',len(unresolved),'unknown aliases',len(unknown_aliases))

if args.require_complete and not report['mapping_complete']:
    print('Incomplete TI2 control coverage; see report for unresolved mappings and audit scope.',file=sys.stderr)
    raise SystemExit(1)
