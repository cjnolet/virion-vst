"""Opt-in paired OSC and FILTER Path plots for the matching runtime profile."""

import argparse
import copy
import json
from pathlib import Path
import re
import sys

from build_mpc_skin import dump_tui
import mpc_graphics as graphics
from mpc_host_parameters import bindings, reachable_definitions
from mpc_native_curves import FIXED_TIME, WAVEFORM_CELL_STARTS
from mpc_native_table_surface import ACTIVE_COLOUR, TABLE_COMPONENT, editor_projection
from mpc_navigation import NATIVE_FUNCTION_KEYS, get, put

OSC_CHUNKS = 48
FILTER_BANKS, FILTER_CHUNKS = 2, 16
FILTER_SELECTOR_CARRIER = OSC_CHUNKS + FILTER_BANKS * FILTER_CHUNKS
FILTER_COLOURS = ('ffff304a', 'ffd5d8dc')


def component(node):
    return get(node, 'componentData')


def children(definition):
    return get(definition, 'componentsData')


def unique(items, predicate, description):
    matches = [item for item in items if predicate(item)]
    if len(matches) != 1:
        raise ValueError(f'Expected one {description}')
    return matches[0]


def dimensions(node):
    return tuple(map(int, get(get(node, 'bounds'), 'bounds').split()))


def editor_children(tabs, group):
    tab = unique(tabs, lambda tab: (get(tab, 'fnKeyIndex'), get(tab, 'fnKeySubIndex')) ==
                 (NATIVE_FUNCTION_KEYS.index(group), 0), f'{group} editor tab')
    return children(get(tab, 'componentDefinition'))


def root(ui, name, kind, bounds, gates=None):
    return ui.entry(name, kind, ui.obj(('version', 1), ('handleName', 'Data')),
                    bounds, 'No', 'Show', 'Always', remap=[('Data', FIXED_TIME)], invalidating=gates)


def path(ui, name, handle, width, height, colour):
    return ui.entry(name, 'Path',
                    ui.obj(('version', 1), ('handleName', handle), ('path', ''),
                           ('drawPath', True), ('colour', colour), ('opacity', 1.0)),
                    f'0 0 {width} {height}', 'No', 'Show', 'Always')


def install(ui, tui, parameters):
    page = get(tui, 'pageData')
    tabs = get(page, 'tabs')
    definitions = get(get(page, 'componentDefinitions'), 'localComponentDefinitions')
    by_name = {get(entry, 'key'): get(entry, 'value') for entry in definitions}
    if any(name.startswith('CompactEditor') for name in by_name):
        raise ValueError('The compact editor Path profile is already mounted')
    by_id = {parameter['id']: index for index, parameter in enumerate(parameters)}
    aliases = graphics.native_mpc_parameter_aliases(parameters)
    reserved = bindings(tabs) | bindings(reachable_definitions(page)) | bindings(get(page, 'replacementStrings'))

    def parameter(identity):
        index = by_id[identity]
        physical = aliases.get(index, index)
        if not 0 <= physical < graphics.NATIVE_MPC_PARAMETER_LIMIT:
            raise ValueError(f'Unaddressable MPC handle for {identity}')
        return physical, f'Parameter {physical}'

    def carrier(osc, ordinal):
        layer, point = divmod(ordinal, graphics.NATIVE_TABLE_POINTS)
        identity = graphics.native_table_key(osc, layer, point)
        physical, handle = parameter(identity)
        detail = parameters[by_id[identity]]
        if physical in reserved or not detail.get('readonly') or detail.get('hostHidden') or detail.get('retired'):
            raise ValueError(f'Compact editor Path transport would overwrite an active or unpublished handle: {identity}')
        reserved.add(physical)
        return handle

    additions = []
    edits = []

    def define(name, nodes):
        additions.append(ui.obj(('key', name), ('value',
            ui.component_definition([], nodes, '00000000', ignore_mouse=True))))

    osc_children = editor_children(tabs, 'OSC')
    osc_mounts = {}
    removed_scopes = set()
    for osc in range(2):
        number = osc + 1
        backdrop = unique(osc_children, lambda node: get(component(node), 'name') ==
                          f'Source {number} waveform backdrop', f'Source {number} waveform backdrop')
        x, y, width, height = dimensions(backdrop)
        if (width, height) != (580, 204):
            raise ValueError('Compact editor Path transport requires the 580 by 204 paired OSC viewport')
        projection = editor_projection(osc)
        surface_key = f'{TABLE_COMPONENT}{projection.suffix}{osc}'
        surface = unique(osc_children, lambda node: get(component(node), 'type') == surface_key, surface_key)
        unique(osc_children, lambda node: get(component(node), 'name') ==
               f'Source {number} readonly waveform', f'Source {number} waveform shield')
        pattern = re.compile(rf'Source {number} scope (\d+)')
        scopes = [(int(match[1]), node) for node in osc_children
                  if (match := pattern.fullmatch(get(component(node), 'name', '')))]
        if sorted(index for index, _ in scopes) != list(WAVEFORM_CELL_STARTS):
            raise ValueError(f'Unexpected paired waveform layout for Source {number}')
        removed_scopes.update(id(node) for _, node in scopes)

        surface_children = children(by_name[surface_key])
        unique(surface_children, lambda node: get(component(node), 'type') == 'Path' and
               get(component(node), 'name') == 'Dense wavetable reference', 'dense wavetable reference Path')
        focus_kinds = {f'NativeWavetableFocus{projection.suffix}{osc}_{index}'
                       for index in range(graphics.NATIVE_TABLE_FOCUS_LAYOUTS)}
        focus_nodes = [node for node in surface_children if get(component(node), 'type') in focus_kinds]
        if len(focus_nodes) != len(focus_kinds) or {get(component(n), 'type') for n in focus_nodes} != focus_kinds:
            raise ValueError(f'Unexpected wavetable focus layouts for Source {number}')
        edits.append((surface_children, [node for node in surface_children
                                         if get(component(node), 'type') not in focus_kinds]))

        name = f'CompactEditorOscillator{number}'
        define(name, [path(ui, f'Source {number} path chunk {chunk+1}', carrier(osc, chunk),
                           width, height, ACTIVE_COLOUR) for chunk in range(OSC_CHUNKS)])
        # Paint on top of the dense reference surface. Unavailable labels and
        # other controls keep their original relative order.
        osc_mounts[id(surface)] = root(ui, f'Source {number} compact editor trace', name,
                                       f'{x} {y} {width} {height}')
    osc_result = []
    for node in osc_children:
        if id(node) not in removed_scopes:
            osc_result.append(node)
        if id(node) in osc_mounts:
            osc_result.append(osc_mounts[id(node)])
    edits.append((osc_children, osc_result))

    filter_children = editor_children(tabs, 'FILTER')
    selector = carrier(0, FILTER_SELECTOR_CARRIER)
    filter_mounts = {}
    removed_responses = set()
    for channel, colour in enumerate(FILTER_COLOURS):
        number = channel + 1
        old_names = [f'FilterResponse{suffix}{channel}' for suffix in ('', 'PreviewA', 'PreviewB')]
        original, *previews = [unique(filter_children, lambda node: get(component(node), 'type') == name, name)
                               for name in old_names]
        x, y, width, clip_height = dimensions(original)
        if any(dimensions(node) != (x, y, width, clip_height) for node in previews):
            raise ValueError(f'Filter {number} response geometries disagree')
        shield = unique(children(by_name[old_names[0]]),
                        lambda node: get(component(node), 'type') == 'NativeGraphReadOnlyShield',
                        f'Filter {number} read-only graph shield')
        left, top, full_width, height = dimensions(shield)
        if (left, top, full_width, height) != (0, 0, 434, 112) or width != full_width or clip_height != height - 4:
            raise ValueError('Compact editor Path transport requires the 434 by 112 FILTER viewport')
        available = f'IndexedEnabling/1/2/{parameter(f"visual.filter{channel}.available")[1]}'
        frame = parameter('visual.filter.frame')[1]
        for layer, node in enumerate((original, *previews)):
            gates = get(get(node, 'bounds'), 'additionalInvalidatingHandles', [])
            if gates != [available, f'IndexedEnabling/{layer}/3/{frame}']:
                raise ValueError(f'Unexpected response visibility for Filter {number}')

        name = f'CompactEditorFilter{number}'
        banks = []
        for bank in range(FILTER_BANKS):
            bank_name = f'{name}Bank{bank}'
            offset = OSC_CHUNKS + FILTER_CHUNKS * bank
            define(bank_name, [path(ui, f'Filter {number} bank {bank} path chunk {chunk+1}',
                                    carrier(channel, offset + chunk), width, height, colour)
                               for chunk in range(FILTER_CHUNKS)])
            banks.append(root(ui, f'Filter {number} bank {bank}', bank_name, f'0 0 {width} {height}',
                              [f'IndexedEnabling/{bank}/{FILTER_BANKS}/{selector}']))
        define(name, [*banks, shield])
        mount = copy.deepcopy(original)
        put(component(mount), 'type', name)
        put(component(mount), 'name', f'Filter {number} compact editor response')
        # Keep the original clip at the dB floor, the availability gate, and
        # the complete dimensions of the original curve inside that clip.
        put(get(mount, 'bounds'), 'additionalInvalidatingHandles', [available])
        filter_mounts[id(original)] = mount
        removed_responses.update(id(node) for node in previews)
    edits.append((filter_children, [filter_mounts.get(id(node), node) for node in filter_children
                                   if id(node) not in removed_responses]))

    for target, replacement in edits:
        target[:] = replacement
    definitions.extend(additions)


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
    temporary = args.tui.with_name('.compact-editor-TUI.json')
    temporary.write_text(dump_tui(ui, tui)+'\n')
    temporary.replace(args.tui)
    print('Compact editor profile: 96 paired OSC Paths and 64 FILTER Paths')


if __name__ == '__main__':
    main()
