"""Stage the earlier OSC curve construction for a hardware comparison.

Only a new TUI and receipt are written. Never installs or restarts an MPC.
The production generator remains unchanged. See docs/research/osc-curve-regression.md.
"""
import argparse
import copy
import hashlib
import json
from pathlib import Path
import re
import sys
import tempfile
import zipfile


def get(obj, key, default=None):
    return next((value for name, value in obj if name == key), default)

def put(obj, key, value):
    for index, (name, _) in enumerate(obj):
        if name == key:
            obj[index] = (key, value)
            return
    raise ValueError(f'Missing {key}')

def prepare(ui, source):
    """Restore direct sample handles and explicit bounds only in OSC plots."""
    candidate = copy.deepcopy(source)
    page = get(candidate, 'pageData')
    entries = get(get(page, 'componentDefinitions'), 'localComponentDefinitions')
    original_count = len(entries)
    definitions = {get(entry, 'key'): get(entry, 'value') for entry in entries}
    groups = {}
    roots = []
    cells = 0

    def visit(node, stack=()):
        nonlocal cells
        component = get(node, 'componentData')
        key = get(component, 'type')
        if key not in definitions:
            return
        if key in stack:
            raise ValueError('Recursive plot component')
        if key.startswith('NativeCurveCell_'):
            children = get(definitions[key], 'componentsData')
            if len(children) != 1 or get(get(children[0], 'componentData'), 'type') != 'Envelope':
                raise ValueError('Expected one Envelope per curve cell')
            data = get(get(children[0], 'componentData'), 'data')
            bindings = {get(pair, 'key'): get(pair, 'value')
                        for pair in get(get(node, 'handle remapping'), 'map')}
            if list(bindings) != ['Data', 'CurveLevel0', 'CurveLevel1', 'CurveLevel2', 'CurveLevel3']:
                raise ValueError('Expected the original four curve sample aliases')
            bounds = get(node, 'bounds')
            if get(bounds, 'boundsType') != 'Absolute':
                raise ValueError('Expected absolute plot placement')
            _, _, width, height = map(int, get(bounds, 'bounds').split())
            step, remainder = divmod(width - 1, 3)
            if remainder or step < 1 or height < 2:
                raise ValueError('Invalid curve clip geometry')
            clone = copy.deepcopy(definitions[key])
            envelope = get(clone, 'componentsData')[0]
            direct_data = get(get(envelope, 'componentData'), 'data')
            for field, value in list(direct_data):
                if field.endswith('Handle'):
                    put(direct_data, field, bindings.get(value, value))
            area = get(envelope, 'bounds')
            expected = '0, 0, (parent.width - 1) / 3 * 5 + 1, parent.height'
            if get(area, 'relativeBounds') != expected:
                raise ValueError('Unrecognized curve geometry; refusing to change it')
            absolute = get(ui.entry('Original native curve', 'Envelope', direct_data,
                f'0 0 {5 * step + 1} {height}', 'No', 'Show', 'Always'), 'bounds')
            nonspatial = lambda fields: [(field, value) for field, value in fields
                if field not in ('boundsType', 'relativeBounds', 'bounds')]
            if nonspatial(area) != nonspatial(absolute):
                raise ValueError('Unexpected curve interaction flags')
            put(envelope, 'bounds', absolute)
            name = f'NativeCurveCellOriginal{len(entries)}'
            if name in definitions:
                raise ValueError('Conflicting generated curve name')
            entries.append(ui.obj(('key', name), ('value', clone)))
            put(component, 'type', name)
            pairs = get(get(node, 'handle remapping'), 'map')
            pairs[:] = [pair for pair in pairs if get(pair, 'key') == 'Data']
            for field, value in data:
                expected_value = bindings.get(value, value) if field.endswith('Handle') else value
                if get(direct_data, field) != expected_value:
                    raise ValueError(f'Changed curve sample or style: {field}')
            cells += 1
            return
        if key not in groups:
            clone = copy.deepcopy(definitions[key])
            for child in get(clone, 'componentsData'):
                visit(child, (*stack, key))
            name = key + '_OriginalCurveConstruction'
            if name in definitions:
                raise ValueError('Conflicting generated group name')
            groups[key] = name
            entries.append(ui.obj(('key', name), ('value', clone)))
        put(component, 'type', groups[key])

    for tab in get(page, 'tabs'):
        if get(tab, 'tabName') not in ('MAIN', 'OSC', 'Oscillator 1'):
            continue
        for node in get(get(tab, 'componentDefinition'), 'componentsData'):
            component = get(node, 'componentData')
            if get(component, 'type').startswith('NativeWavetableSurface') or re.fullmatch(
                    r'(?:Overview source|Source) [1-3] scope [0-9]+', get(component, 'name', '')):
                roots.append((node, copy.deepcopy(node)))
                visit(node)
    if not cells:
        raise ValueError('No oscillator curve placements')
    # Restore roots in place, compare the entire ordered input, then reapply.
    changed = [copy.deepcopy(node) for node, _ in roots]
    additions = entries[original_count:]
    del entries[original_count:]
    for node, original in roots:
        node[:] = original
    if candidate != source:
        raise ValueError('Changed a non-oscillator field')
    entries.extend(additions)
    for (node, _), replacement in zip(roots, changed, strict=True):
        node[:] = replacement
    return candidate, dict(mode='original-curve-construction',
        historical_revision="f909aa7dba0588f161bfd2e553332d239eb9c2da", root_placements=len(roots),
        historical_cell_placements=cells, exact_inverse=True,
        visible_samples_and_styles_unchanged=True)


def prepare_waveform_overlap(ui, source):
    """Overlap complete waveform intervals instead of clipped endpoint caps."""
    from mpc_native_curves import LEVEL_KEYS, WAVEFORM_CELL_STARTS
    candidate = copy.deepcopy(source)
    page = get(candidate, 'pageData')
    entries = get(get(page, 'componentDefinitions'), 'localComponentDefinitions')
    definitions = {get(entry, 'key'): get(entry, 'value') for entry in entries}
    original_count = len(entries)
    restored_roots = []
    old_count = new_count = 0
    for tab in get(page, 'tabs'):
        if get(tab, 'tabName') not in ('MAIN', 'OSC', 'Oscillator 1'):
            continue
        nodes = get(get(tab, 'componentDefinition'), 'componentsData')
        groups = {}
        for position, node in enumerate(nodes):
            name = get(get(node, 'componentData'), 'name', '')
            match = re.fullmatch(r'((?:Overview source|Source) [1-3] scope) ([0-9]+)', name)
            if match:
                groups.setdefault(match[1], []).append((int(match[2]), position, node))
        if not groups:
            raise ValueError('Missing oscillator waveform groups')
        replacements = {}
        removed_positions = set()
        for prefix, cells in groups.items():
            cells.sort()
            if [point for point, _, _ in cells] != list(range(0, 96, 3)):
                raise ValueError('Expected the original 32 waveform cells; refusing to compound a change')
            levels = {}
            template = cells[0][2]
            x, y, width, height = map(int, get(get(template, 'bounds'), 'bounds').split())
            step, remainder = divmod(width-1, 3)
            if remainder or step < 1:
                raise ValueError('Invalid waveform cell geometry')
            reference_flags = [(key, value) for key, value in get(template, 'bounds') if key != 'bounds']
            style = None
            for point, _, node in cells:
                area = get(node, 'bounds')
                if get(area, 'bounds') != f'{x+point*step} {y} {width} {height}' or [
                        (key, value) for key, value in area if key != 'bounds'] != reference_flags:
                    raise ValueError('Waveform cells have inconsistent geometry or visibility')
                kind = get(get(node, 'componentData'), 'type')
                children = get(definitions[kind], 'componentsData')
                if len(children) != 1 or get(get(children[0], 'componentData'), 'type') != 'Envelope':
                    raise ValueError('Expected one Envelope per waveform cell')
                data = get(get(children[0], 'componentData'), 'data')
                bindings = {get(pair, 'key'): get(pair, 'value') for pair in get(get(node, 'handle remapping'), 'map')}
                samples = [bindings.get(get(data, key), get(data, key)) for key in LEVEL_KEYS[:4]]
                resolved_tail = bindings.get(get(data, LEVEL_KEYS[4]), get(data, LEVEL_KEYS[4]))
                if resolved_tail != samples[-1]:
                    raise ValueError('Unexpected waveform tail binding')
                current_style = [(key, value) for key, value in data if key not in LEVEL_KEYS]
                if style is not None and style != current_style:
                    raise ValueError('Inconsistent waveform cell style or timing')
                style = current_style
                for offset, sample in enumerate(samples):
                    if point+offset in levels and levels[point+offset] != sample:
                        raise ValueError('Source waveform endpoints disagree')
                    levels[point+offset] = sample
            if set(levels) != set(range(97)):
                raise ValueError('Incomplete waveform sample grid')
            template_kind = get(get(template, 'componentData'), 'type')
            replacement = []
            for point in WAVEFORM_CELL_STARTS:
                definition = copy.deepcopy(definitions[template_kind])
                data = get(get(get(definition, 'componentsData')[0], 'componentData'), 'data')
                for offset, key in enumerate(LEVEL_KEYS):
                    put(data, key, levels[point+min(offset, 3)])
                key = f'NativeCurveCellOverlap{len(entries)}'
                if key in definitions:
                    raise ValueError('Conflicting waveform definition name')
                entries.append(ui.obj(('key', key), ('value', definition)))
                node = copy.deepcopy(template)
                put(get(node, 'componentData'), 'type', key)
                put(get(node, 'componentData'), 'name', f'{prefix} {point}')
                put(get(node, 'bounds'), 'bounds', f'{x+point*step} {y} {width} {height}')
                pairs = get(get(node, 'handle remapping'), 'map')
                pairs[:] = [pair for pair in pairs if get(pair, 'key') == 'Data']
                replacement.append(node)
            replacements[cells[0][1]] = replacement
            removed_positions.update(position for _, position, _ in cells)
            old_count += len(cells)
            new_count += len(replacement)
        original = copy.deepcopy(nodes)
        nodes[:] = [child for position, node in enumerate(nodes) for child in
                    (replacements[position] if position in replacements else
                     [] if position in removed_positions else [node])]
        restored_roots.append((nodes, original, copy.deepcopy(nodes)))
    if not new_count:
        raise ValueError('No waveform cells found')
    additions = entries[original_count:]
    del entries[original_count:]
    for nodes, original, _ in restored_roots:
        nodes[:] = original
    if candidate != source:
        raise ValueError('Changed a non-waveform field')
    entries.extend(additions)
    for nodes, _, changed in restored_roots:
        nodes[:] = changed
    return candidate, dict(mode='overlapping-waveform-intervals', old_waveform_cells=old_count,
        new_waveform_cells=new_count, exact_inverse=True, existing_97_sample_grid_preserved=True,
        waveform_style_and_timing_preserved=True, table_surfaces_unchanged=True)


def prepare_osc_table_isolation(ui, source):
    """Remove only OSC table drawings from the failed Path-scope profile.

    Keep their shields, every scope Path, MAIN, controls, replacement lists
    and parameter projection. This is an opt-in diagnostic, not a renderer.
    """
    del ui
    candidate = copy.deepcopy(source)
    page = get(candidate, 'pageData')
    entries = get(get(page, 'componentDefinitions'), 'localComponentDefinitions')
    definitions = {get(entry, 'key'): get(entry, 'value') for entry in entries}
    targets = {key for key in definitions if re.fullmatch(r'NativeWavetableSurfaceEditor(?:Detail)?[0-2]',key)}
    sources = {key[-1] for key in targets}
    if sources not in ({'0','1'},{'0','1','2'}) or sum(get(entry, 'key') in targets for entry in entries)!=len(sources):
        raise ValueError('Expected one OSC editor surface for each wavetable-capable source')

    def root(tab):
        return get(tab, 'componentDefinition') or definitions[get(tab, 'componentName')]

    def reachable(scene, stack=()):
        result = set()
        for node in get(scene, 'componentsData', []):
            kind = get(get(node, 'componentData'), 'type')
            if kind not in definitions:
                continue
            if kind in stack:
                raise ValueError('Recursive native component')
            result.add(kind)
            result.update(reachable(definitions[kind], (*stack, kind)))
        return result

    tabs = get(page, 'tabs')
    osc_tabs = [tab for tab in tabs if get(tab, 'fnKeyIndex') == 1]
    osc_targets = set().union(*(reachable(root(tab)) for tab in osc_tabs)) & targets
    if osc_targets != targets:
        raise ValueError('Expected all editor surfaces on OSC')
    for tab in tabs:
        if get(tab, 'fnKeyIndex') != 1 and targets & reachable(root(tab)):
            raise ValueError('OSC table definitions are shared with another tab')
    scopes = [node for tab in osc_tabs for node in get(root(tab), 'componentsData')
              if re.fullmatch(r'Source [1-3] Path interval [0-9]+',
                              get(get(node, 'componentData'), 'name', ''))]
    if len(scopes) != 288 or any(get(get(node, 'componentData'), 'type') != 'Path'
                                 for node in scopes):
        raise ValueError('This comparison requires all 288 Path-scope widgets')
    removed = {}

    def require_drawing(nodes, stack=()):
        for node in nodes:
            component = get(node, 'componentData')
            kind = get(component, 'type')
            if get(get(component, 'data'), 'actions', []):
                raise ValueError('Interactive plot descendant')
            if kind in definitions:
                definition = definitions[kind]
                if kind in stack or get(definition, 'actions', []):
                    raise ValueError('Interactive or recursive plot definition')
                require_drawing(get(definition, 'componentsData'), (*stack, kind))
            elif kind not in ('Envelope', 'Path', 'Label', 'Separator'):
                raise ValueError(f'Unexpected plot descendant: {kind}')
            else:
                removed[kind] = removed.get(kind, 0) + 1

    saved = {}
    for key in sorted(targets):
        definition = definitions[key]
        nodes = get(definition, 'componentsData')
        shields = [node for node in nodes if
                   get(get(node, 'componentData'), 'type') == 'NativeGraphReadOnlyShield']
        if len(shields) != 1 or len(nodes) <= 1 or get(definition, 'actions', []):
            raise ValueError(f'Unexpected OSC table structure: {key}')
        require_drawing([node for node in nodes if node not in shields])
        saved[key] = nodes
        put(definition, 'componentsData', shields)
    inverse = copy.deepcopy(candidate)
    for entry in get(get(get(inverse, 'pageData'), 'componentDefinitions'), 'localComponentDefinitions'):
        key = get(entry, 'key')
        if key in saved:
            put(get(entry, 'value'), 'componentsData', saved[key])
    if inverse != source:
        raise ValueError('OSC table isolation inverse proof failed')
    return candidate, dict(mode='path-scopes-without-osc-table-widgets', exact_inverse=True,
        changed_definitions=sorted(targets), removed_native_drawing_leaves=removed,
        osc_scope_paths_preserved=288, main_tab_and_drawings_unchanged=True,
        controls_actions_bindings_and_parameter_projection_preserved=True,
        replacement_lists_preserved=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk', required=True, type=Path)
    parser.add_argument('--archive', required=True, type=Path)
    parser.add_argument('--out', required=True, type=Path)
    parser.add_argument('--host-parameters', required=True, type=int)
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument('--overlap-waveforms', action='store_true',
                        help='Repaint complete shared waveform intervals across cell joins')
    modes.add_argument('--without-osc-table-widgets', action='store_true',
                       help='Diagnostic: retain Path scopes but remove only OSC wavetable drawings')
    args = parser.parse_args()
    if args.out.exists():
        parser.error('Output must be fresh')
    sys.path.insert(0, str(args.sdk / 'tools'))
    import gen_ui as ui
    import validate
    with zipfile.ZipFile(args.archive) as archive:
        names = [name for name in archive.namelist() if name.endswith('/Plugin Skins/TUI.json')]
        if len(names) != 1:
            raise ValueError('Expected one plugin skin')
        source_bytes = archive.read(names[0])
        source = json.loads(source_bytes, object_pairs_hook=ui.Obj)
        transform = (prepare_osc_table_isolation if args.without_osc_table_widgets else
                     prepare_waveform_overlap if args.overlap_waveforms else prepare)
        candidate, receipt = transform(ui, source)
        output = ''.join(line.lstrip(' ') for line in ui.dump_json(candidate).split('\n')) + '\n'
        if json.loads(output, object_pairs_hook=ui.Obj) != candidate:
            raise ValueError('Ordered JSON roundtrip failed')
        prefix = names[0].removesuffix('TUI.json')
        # Validate against the archive's actual images/Q-Links, then release copies.
        with tempfile.TemporaryDirectory(prefix='virion-osc-models-') as temporary:
            skins = Path(temporary)
            for name in archive.namelist():
                if name.startswith(prefix) and not name.endswith('/'):
                    relative = Path(name[len(prefix):])
                    if relative.is_absolute() or '..' in relative.parts:
                        raise ValueError('Unsafe archive member')
                    target = skins / relative
                    target.parent.mkdir(parents=True, exist_ok=True)
                    target.write_bytes(archive.read(name))
            (skins / 'TUI.json').write_text(output)
            report = validate.Report()
            validate.check_skins(report, str(skins), args.host_parameters)
            if report.errors or report.warnings:
                raise ValueError('Skin validation did not pass cleanly')
        receipt.update(diagnostic_only=True, installed=False,
            source_archive=str(args.archive.resolve()),
            source_archive_sha256=hashlib.sha256(args.archive.read_bytes()).hexdigest(),
            source_tui_sha256=hashlib.sha256(source_bytes).hexdigest(),
            candidate_tui_sha256=hashlib.sha256(output.encode()).hexdigest(),
            host_parameter_count=args.host_parameters, sdk_errors=report.errors,
            sdk_warnings=report.warnings, temporary_validation_copies_removed=True,
            hardware_verified=False)
        args.out.mkdir(parents=True)
        (args.out / 'TUI.json').write_text(output)
        (args.out / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
        print(json.dumps(receipt, indent=2))

if __name__ == '__main__':
    main()
