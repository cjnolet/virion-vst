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

PROFILE = 'virion-scope-paths.profile'
MARKER = 'VIRION_SCOPE_PATHS_1'
INTERVALS, STEP, HEIGHT, PADDING = 96, 4, 204, 4


def install(ui, tui, parameters):
    page = get(tui, 'pageData')
    definitions = {get(row, 'key'): get(row, 'value') for row in
                   get(get(page, 'componentDefinitions'), 'localComponentDefinitions')}
    for view in ('Overview', 'Editor'):
        for osc in range(3):
            surface = definitions.get(f'NativeWavetableSurface{view}{osc}')
            if not surface or not any(get(get(node, 'componentData'), 'type') == 'Path'
                    and get(get(node, 'componentData'), 'name') == 'Dense wavetable reference'
                    for node in get(surface, 'componentsData')):
                raise ValueError('OSC Path transport requires the dense wavetable skin first')
    from mpc_host_parameters import bindings, reachable_definitions
    live = bindings(get(page, 'tabs')) | bindings(reachable_definitions(page))
    tabs = [tab for tab in get(page, 'tabs') if get(tab, 'tabName') == 'OSC']
    if len(tabs) != 1:
        raise ValueError('Expected one native OSC tab')
    nodes = get(get(tabs[0], 'componentDefinition'), 'componentsData')
    by_id = {p['id']: index for index, p in enumerate(parameters)}
    aliases = graphics.native_mpc_parameter_aliases(parameters)
    groups = {}
    for position, node in enumerate(nodes):
        match = re.fullmatch(r'Source ([1-3]) scope ([0-9]+)', get(get(node, 'componentData'), 'name', ''))
        if match:
            groups.setdefault(int(match[1])-1, []).append((int(match[2]), position, node))
    if set(groups) != {0, 1, 2}:
        raise ValueError('Expected all three waveform scopes')
    replacements = {}
    removed = set()
    for osc, cells in groups.items():
        cells.sort()
        starts = [point for point, _, _ in cells]
        if starts not in (list(range(0, 96, 3)), list(mpc_native_curves.WAVEFORM_CELL_STARTS)):
            raise ValueError('Unexpected source scope layout')
        first = cells[0][2]
        x, y, width, height = map(int, get(get(first, 'bounds'), 'bounds').split())
        if (width, height) != (3*STEP+1, HEIGHT):
            raise ValueError('This profile supports the combined native OSC editor only')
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
        replacements[cells[0][1]] = paths
        removed.update(position for _, position, _ in cells)
    nodes[:] = [child for position, node in enumerate(nodes) for child in
                (replacements[position] if position in replacements else
                 [] if position in removed else [node])]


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
