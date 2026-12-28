"""Opt-in OSC waveform Path skin; requires the matching runtime profile."""
import argparse
import copy
import json
from pathlib import Path
import re
import sys

from build_mpc_skin import dump_tui
import mpc_graphics as graphics
import mpc_native_curves
from mpc_navigation import get, put
from mpc_native_table_surface import OSC_EDITOR, TABLE_COMPONENT, editor_projection

PROFILE = 'virion-scope-paths.profile'
MARKER = 'VIRION_SCOPE_PATHS_1'
INTERVALS, STEP, HEIGHT, PADDING = 96, 4, 204, 4


def install(ui, tui, parameters):
    page = get(tui, 'pageData')
    definitions = {get(row, 'key'): get(row, 'value') for row in
                   get(get(page, 'componentDefinitions'), 'localComponentDefinitions')}
    for osc in range(3):
        detail=next((projection.suffix for projection in (editor_projection(osc),OSC_EDITOR)
                     if f'{TABLE_COMPONENT}{projection.suffix}{osc}' in definitions), '')
        if osc==2 and not detail and f'{TABLE_COMPONENT}Overview{osc}' not in definitions:
            continue
        for view in ('Overview',detail):
            surface = definitions.get(f'{TABLE_COMPONENT}{view}{osc}')
            if not surface or not any(get(get(node, 'componentData'), 'type') == 'Path'
                    and get(get(node, 'componentData'), 'name') == 'Dense wavetable reference'
                    for node in get(surface, 'componentsData')):
                raise ValueError('OSC Path transport requires the dense wavetable skin first')
    from mpc_host_parameters import bindings, reachable_definitions
    live = bindings(get(page, 'tabs')) | bindings(reachable_definitions(page))
    tabs = [tab for tab in get(page, 'tabs') if get(tab, 'fnKeyIndex') == 1]
    by_id = {p['id']: index for index, p in enumerate(parameters)}
    aliases = graphics.native_mpc_parameter_aliases(parameters)
    groups = {}
    for tab in tabs:
        nodes = get(get(tab, 'componentDefinition'), 'componentsData')
        for node in nodes:
            match = re.fullmatch(r'Source ([1-3]) scope ([0-9]+)', get(get(node, 'componentData'), 'name', ''))
            if match:
                osc=int(match[1])-1
                nodes_for_osc,cells=groups.setdefault(osc,(nodes,[]))
                if nodes_for_osc is not nodes:
                    raise ValueError('Source scope is mounted on multiple OSC pages')
                cells.append((int(match[2]),node))
    if set(groups) != {0, 1, 2}:
        raise ValueError('Expected all three waveform scopes')
    for osc,(nodes,cells) in groups.items():
        cells.sort()
        starts = [point for point, _ in cells]
        if starts not in (list(range(0, 96, 3)), list(mpc_native_curves.WAVEFORM_CELL_STARTS)):
            raise ValueError('Unexpected source scope layout')
        first = cells[0][1]
        x, y, width, height = map(int, get(get(first, 'bounds'), 'bounds').split())
        step,remainder=divmod(width-1,3)
        if remainder or step<STEP or height<HEIGHT:
            raise ValueError('Source scope too small for the fixed-size Path transport')
        # The runtime supplies fixed-size Path strings. Center them in the
        # larger editor viewport without changing their cache coordinates.
        x+=(step-STEP)*INTERVALS//2
        y+=(height-HEIGHT)//2
        paths = []
        for point in range(INTERVALS):
            index = by_id[graphics.native_table_key(osc, point//graphics.NATIVE_TABLE_POINTS,
                                                   point%graphics.NATIVE_TABLE_POINTS)]
            handle = aliases.get(index, index)
            if handle in live or not parameters[index].get('readonly'):
                raise ValueError('OSC Path transport would overwrite an active or editable handle')
            path = ui.entry(f'Source {osc+1} Path interval {point}', 'Path', ui.obj(
                ('version', 1), ('handleName', f'Parameter {handle}'), ('path', ''),
                ('drawPath', False), ('colour', 'ffff304a'), ('opacity', 1.0)),
                f'{x+point*STEP-PADDING} {y} {STEP+2*PADDING} {HEIGHT}',
                'No', 'Show', 'Always')
            # Retain the exact existing algorithm visibility and input policy.
            bounds = get(path, 'bounds')
            for key, value in get(first, 'bounds'):
                if key not in ('bounds', 'boundsType'):
                    put(bounds, key, copy.deepcopy(value))
            paths.append(path)
        # The old combined page also works. Remove matches by identity since a
        # previous scope replacement on the same page can shift these positions.
        originals={id(node) for _,node in cells}
        first_index=next(index for index,node in enumerate(nodes) if id(node) in originals)
        nodes[:]=nodes[:first_index]+paths+[node for node in nodes[first_index:] if id(node) not in originals]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk', type=Path, required=True)
    parser.add_argument('--tui', type=Path, required=True)
    parser.add_argument('--parameters', type=Path, required=True)
    args = parser.parse_args()
    sys.path.insert(0, str(args.sdk/'tools'))
    import gen_ui as ui
    tui = json.loads(args.tui.read_text(), object_pairs_hook=ui.Obj)
    install(ui, tui, json.loads(args.parameters.read_text()))
    args.tui.write_text(dump_tui(ui, tui)+'\n')
    print('OSC Path profile: 288 bounded runtime Path strings; MAIN and table surfaces preserved')


if __name__ == '__main__':
    main()
