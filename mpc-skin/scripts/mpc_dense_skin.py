"""Install locally derived dense paths into a staged native MPC skin."""
import argparse
from dataclasses import replace
import json
from pathlib import Path
import sys

from mpc_dense_table_paths import DEFAULT_DEPTH_COUNT, HIGH_DEPTH_COUNT, TABLE_COUNT, encode_table_paths
from mpc_graphics import NATIVE_MPC_PARAMETER_LIMIT, native_mpc_parameter_aliases, native_table_path_key
from mpc_navigation import get
from mpc_native_table_surface import DETAIL, OSC_EDITOR, OVERVIEW, TABLE_COMPONENT, TABLE_REFERENCE_COMPONENT, editor_projection, overview_projection


def install(ui, tui, parameters, samples, depth_count=DEFAULT_DEPTH_COUNT):
    page=get(tui,'pageData')
    definitions=get(get(page,'componentDefinitions'),'localComponentDefinitions')
    definitions_by_key={get(item,'key'):get(item,'value') for item in definitions}
    replacements=get(page,'replacementStrings')
    existing={get(entry,'key') for entry in replacements}
    by_id={entry['id']:index for index,entry in enumerate(parameters)}
    aliases=native_mpc_parameter_aliases(parameters)
    def parameter(identity):
        index=by_id[identity]
        physical=aliases.get(index,index)
        if not 0<=physical<NATIVE_MPC_PARAMETER_LIMIT:
            raise ValueError(f'Unaddressable MPC handle for {identity}')
        return f'Parameter {physical}'

    removed=set()
    initial_bindings=len(replacements)
    overview=definitions_by_key[f'{TABLE_COMPONENT}{OVERVIEW.suffix}0']
    reference=next(node for node in get(overview,'componentsData')
                   if get(get(node,'componentData'),'type')==f'{TABLE_REFERENCE_COMPONENT}{OVERVIEW.suffix}0')
    overview_height=int(get(get(reference,'bounds'),'bounds').split()[3])
    paths_by_projection={}
    overview=overview_projection(overview_height)
    for osc in range(3):
        detail=next((projection for projection in (editor_projection(osc),OSC_EDITOR,DETAIL)
                     if f'{TABLE_COMPONENT}{projection.suffix}{osc}' in definitions_by_key),None)
        has_overview=f'{TABLE_COMPONENT}{overview.suffix}{osc}' in definitions_by_key
        if osc==2 and detail is None and not has_overview:
            continue
        if detail is None or not has_overview:
            raise ValueError(f'Incomplete editor and overview geometry for OSC {osc+1}')
        for is_overview,projection in ((False,detail),(True,overview)):
            surface_key=f'{TABLE_COMPONENT}{projection.suffix}{osc}'
            surface=definitions_by_key[surface_key]
            references=f'{TABLE_REFERENCE_COMPONENT}{projection.suffix}{osc}'
            nodes=get(surface,'componentsData')
            matches=[i for i,node in enumerate(nodes) if get(get(node,'componentData'),'type')==references]
            if len(matches)!=1:
                raise ValueError(f'Expected one {references} component')
            pos=matches[0]
            bounds=get(nodes[pos],'bounds')
            # Match the mounted viewport even when converting an older skin.
            height=int(get(bounds,'bounds').split()[3])
            projection=replace(projection,height=height)
            if projection not in paths_by_projection:
                paths=encode_table_paths(samples,projection,depth_count)
                for table,path in zip(samples,paths,strict=True):
                    if path.count(' z')!=(0 if table is None else depth_count):
                        raise ValueError('Incomplete wavetable reference geometry')
                paths_by_projection[projection]=paths
            paths=paths_by_projection[projection]
            handle=parameter(native_table_path_key(osc,is_overview))
            if handle in existing or len(paths)!=TABLE_COUNT:
                raise ValueError('Conflicting wavetable geometry handle')
            existing.add(handle)
            replacements.append(ui.obj(('key',handle),('value',paths)))
            nodes[pos]=ui.entry('Dense wavetable reference','Path',
                ui.obj(('version',1),('handleName',handle),('path',''),('drawPath',False),
                       ('colour','ff8493a7'),('opacity',1.0)),
                get(bounds,'bounds'),'No','Show','Always',invalidating=get(bounds,'additionalInvalidatingHandles'))
            removed.add(references)
            removed.update(get(get(node,'componentData'),'type')
                           for node in get(definitions_by_key[references],'componentsData'))
    # Leave any shared cell referenced by another component in the description.
    still_used={get(get(node,'componentData'),'type')
                for component in (*[get(tab,'componentDefinition') for tab in get(page,'tabs')],
                                  *[get(entry,'value') for entry in definitions if get(entry,'key') not in removed])
                for node in get(component,'componentsData')}
    definitions[:]=[entry for entry in definitions if get(entry,'key') not in removed-still_used]
    return len(replacements)-initial_bindings


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk',type=Path,required=True)
    parser.add_argument('--tui',type=Path,required=True)
    parser.add_argument('--parameters',type=Path,required=True)
    parser.add_argument('--samples',type=Path,required=True)
    # Keep the standalone exporter/installer pair's 100-slice default. The
    # release wrapper passes the package's slice count explicitly.
    parser.add_argument('--slices',type=int,choices=(DEFAULT_DEPTH_COUNT,HIGH_DEPTH_COUNT),default=HIGH_DEPTH_COUNT)
    args=parser.parse_args()
    sys.path.insert(0,str(args.sdk/'tools'))
    import gen_ui as ui

    base=args.tui.read_text()
    tui=json.loads(base,object_pairs_hook=ui.Obj)
    paths=install(ui,tui,json.loads(args.parameters.read_text()),json.loads(args.samples.read_text()),args.slices)
    # The SDK escapes newlines inside strings. Remove only its layout padding,
    # preserving the ordered keys and repeated version fields in the skin.
    result=''.join(line.lstrip(' ') for line in ui.dump_json(tui).split('\n'))+'\n'
    temporary=args.tui.with_name('.dense-TUI.json')
    temporary.write_text(result)
    temporary.replace(args.tui)
    print(f'Dense wavetable skin: {args.slices} reference slices, {paths} native Path bindings, {len(result.encode()):,} TUI bytes')


if __name__=='__main__':
    main()
