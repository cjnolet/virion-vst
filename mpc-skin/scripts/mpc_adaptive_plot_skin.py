"""Opt-in MPC Path projection for live filters, table highlights and LFOs."""

import argparse
import json
import re
import sys
from pathlib import Path

from build_mpc_skin import dump_tui
from mpc_editor_path_skin import children, component, dimensions, path, root
from mpc_graphics import NATIVE_FILTER_POINTS, key, native_mpc_parameter_aliases, native_table_key
from mpc_navigation import get, put


PROFILE = 'virion-adaptive-plot-paths.profile'
MARKER = 'VIRION_ADAPTIVE_PLOT_PATHS_1'
FILTER_CHUNKS = (8, 16)
TABLE_CHUNKS = 12
LFO_CHOICES = 68


def lfo_ribbon(values):
    """One closed strip per waveform, outside the VST display string ABI."""
    if len(values) != 97 or any(not 0 <= value <= 1 for value in values):
        raise ValueError('Invalid native LFO samples')
    spine = [(12 * i, round(382 * (1 - value)) + 1)
             for i, value in enumerate(values)]
    upper = [(x, max(0, y - 3)) for x, y in spine]
    lower = [(x, min(383, y + 3)) for x, y in reversed(spine)]
    coordinates = ' '.join(f'{x} {y}' for x, y in (*upper[1:], *lower))
    return f'm {upper[0][0]} {upper[0][1]} l {coordinates} z'


def install(ui, tui, parameters, lfo_samples):
    page = get(tui, 'pageData')
    tab_list = get(page, 'tabs')
    definitions = get(get(page, 'componentDefinitions'), 'localComponentDefinitions')
    by_name = {get(row, 'key'): get(row, 'value') for row in definitions}
    tabs = {get(tab, 'tabName'): tab for tab in tab_list}
    by_id = {p['id']: i for i, p in enumerate(parameters)}
    aliases = native_mpc_parameter_aliases(parameters)
    replacements = get(page, 'replacementStrings')
    carriers = set()

    def handle(identity, *, path_value=False):
        index = by_id[identity]
        physical = aliases.get(index, index)
        if path_value:
            if not parameters[index].get('readonly') or not 0 <= physical < 4096 or physical in carriers:
                raise ValueError(f'Invalid adaptive plot carrier {identity}')
            carriers.add(physical)
        return f'Parameter {physical}'

    def tab_handle(tab, handle_name):
        page_index = get(tab, 'fnKeyIndex') + 1
        tab_index = get(tab, 'fnKeySubIndex') + 1
        return f'TabLimited/{page_index}/{tab_index}/0/{handle_name}'

    def define(name, nodes, actions=None, ignore=True):
        if name in by_name:
            raise ValueError(f'Duplicate adaptive plot group {name}')
        value = ui.component_definition(actions or [], nodes, '00000000', ignore_mouse=ignore)
        by_name[name] = value
        definitions.append(ui.obj(('key', name), ('value', value)))

    def interest(tab, identity):
        action = ui.obj(('version', 1), ('onAction', 'Mouse Down'), ('handler', 'Toggle Switch'),
                        ('handleName', tab_handle(tab, handle('ui.graphRequest.' + identity))), ('additionalData', ''))
        name = 'AdaptivePlotInterest' + identity
        if name not in by_name:
            define(name, [], [action], False)
        return name

    def bind_interest(tab, nodes, identity):
        name = interest(tab, identity)
        for node in nodes:
            if get(component(node), 'type') == 'NativeGraphReadOnlyShield':
                put(component(node), 'type', name)

    highlights = 0
    for tab in (tabs['MAIN'], tabs['FILTER']):
        main = get(tab, 'tabName') == 'MAIN'
        graph_nodes = children(get(tab, 'componentDefinition'))
        view = 0 if main else 1
        for channel, colour in enumerate(('ffff304a', 'ffd5d8dc')):
            if main:
                old = [f'MainFilterResponse{channel}_{i}' for i in range(3)]
            else:
                old = [f'FilterResponse{suffix}{channel}' for suffix in ('', 'PreviewA', 'PreviewB')]
            original = next(node for node in graph_nodes if get(component(node), 'type') == old[0])
            x, y, width, clip_height = dimensions(original)
            height = 58 if main else 112
            if width != (241 if main else 434):
                raise ValueError('Unexpected adaptive filter viewport width')
            first_filter_handle = handle('visual.filter.frame')
            banks = []
            for bank in range(2):
                start = bank * sum(FILTER_CHUNKS) + (0 if main else FILTER_CHUNKS[0])
                ids = [handle(key(0, 'filter', channel, NATIVE_FILTER_POINTS[start + i]), path_value=True)
                       for i in range(FILTER_CHUNKS[view])]
                name = f'AdaptiveFilter{view}_{channel}_{bank}'
                define(name, [path(ui, f'Filter path {i}', tab_handle(tab, carrier), width, height, colour)
                              for i, carrier in enumerate(ids)])
                banks.append(root(ui, name, name, f'0 0 {width} {height}',
                                  [f'IndexedEnabling/{bank}/3/{first_filter_handle}']))
            group = f'AdaptiveFilter{view}_{channel}'
            shield = interest(tab, 'oscMix' if main else 'filters')
            banks.append(root(ui, 'Filter plot interest', shield, f'0 0 {width} {height}'))
            define(group, banks)
            selector = [f'IndexedEnabling/1/2/{handle(f"visual.filter{channel}.available")}']
            mount = root(ui, f'Filter {channel+1} response', group, f'{x} {y} {width} {clip_height}', selector)
            graph_nodes[:] = [mount if node is original else node for node in graph_nodes
                              if node is original or get(component(node), 'type') not in old]
    for tab in (tabs['MAIN'], tabs['Oscillators 1 + 2']):
        main = get(tab, 'tabName') == 'MAIN'
        graph_nodes = children(get(tab, 'componentDefinition'))
        for node in graph_nodes:
            match = re.fullmatch(r'NativeWavetableSurface\w*([01])', get(component(node), 'type', ''))
            if not match:
                continue
            osc = int(match[1])
            nodes = children(by_name[get(component(node), 'type')])
            focus = [n for n in nodes if get(component(n), 'type', '').startswith('NativeWavetableFocus')]
            if len(focus) != 9:
                raise ValueError('Unexpected native wavetable highlight layout')
            if not any(get(component(n), 'name') == 'Dense wavetable reference' for n in nodes):
                raise ValueError('Adaptive plots require a baked wavetable reference')
            start = 225 + (0 if main else TABLE_CHUNKS)
            ids = [handle(native_table_key(osc, *divmod(start + i, 25)), path_value=True) for i in range(TABLE_CHUNKS)]
            _, _, width, height = dimensions(node)
            if (width, height) != ((385, 152) if main else (577, 204)):
                raise ValueError('Unexpected adaptive wavetable viewport')
            paths = [path(ui, f'Active wave path {i}', tab_handle(tab, carrier), width, height, 'ffff304a')
                     for i, carrier in enumerate(ids)]
            nodes[:] = [n for n in nodes if n not in focus] + paths
            bind_interest(tab, nodes, 'oscMix' if main else 'osc1')
            highlights += len(ids)
        bind_interest(tab, graph_nodes, 'oscMix' if main else 'osc1')
    bind_interest(tabs['Osc 3 / Unison / Noise / Punch'],
                  children(get(tabs['Osc 3 / Unison / Noise / Punch'], 'componentDefinition')), 'osc3')

    if len(lfo_samples) != LFO_CHOICES:
        raise ValueError('Incomplete native LFO atlas')
    atlas = [lfo_ribbon(values) for values in lfo_samples]
    lfo = tabs['LFO']
    nodes = children(get(lfo, 'componentDefinition'))
    for channel, colour in enumerate(('ffff304a', 'ffd5d8dc')):
        prefix = f'LFO {channel+1} line '
        old = [n for n in nodes if get(component(n), 'name', '').startswith(prefix)]
        if not old:
            raise ValueError('Missing LFO waveform')
        x, y, _, height = dimensions(old[0])
        carrier = handle(key(0, 'lfo', channel, 0), path_value=True)
        scoped = tab_handle(lfo, carrier)
        replacements.append(ui.obj(('key', carrier), ('value', atlas)))
        ribbon = path(ui, f'LFO {channel+1} cached wave', scoped, 577, height, colour)
        put(get(ribbon, 'bounds'), 'bounds', f'{x} {y} 577 {height}')
        put(get(component(ribbon), 'data'), 'drawPath', False)
        nodes[:] = [ribbon if n is old[0] else n for n in nodes if n is old[0] or n not in old]
    bind_interest(lfo, nodes, 'lfos')

    # ADSFR already uses one native widget per envelope. Scope its existing
    # ADSFR bindings to the owning tab, including the editable ENV versions.
    for tab in tab_list:
        for node in children(get(tab, 'componentDefinition')):
            if not get(component(node), 'type', '').startswith('SharedADSREnvelope_'):
                continue
            remapping = get(get(node, 'handle remapping'), 'map')
            if remapping is None:
                raise ValueError('Missing native envelope bindings')
            for entry in remapping:
                source = get(entry, 'value', '')
                if source.startswith('Parameter '):
                    put(entry, 'value', tab_handle(tab, source))
    if len(carriers) != 146 or highlights != 48:
        raise ValueError(f'Unexpected adaptive plot carrier inventory ({len(carriers)})')
    return len(carriers)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk', required=True, type=Path)
    parser.add_argument('--tui', required=True, type=Path)
    parser.add_argument('--parameters', required=True, type=Path)
    parser.add_argument('--lfo-samples', required=True, type=Path)
    args = parser.parse_args()
    sys.path.insert(0, str(args.sdk / 'tools'))
    import gen_ui as ui
    tui = json.loads(args.tui.read_text(), object_pairs_hook=ui.Obj)
    parameters = json.loads(args.parameters.read_text())
    count = install(ui, tui, parameters, json.loads(args.lfo_samples.read_text()))
    args.tui.write_text(dump_tui(ui, tui))
    print(f'Adaptive plots use {count} readonly Path carriers')


if __name__ == '__main__':
    main()
