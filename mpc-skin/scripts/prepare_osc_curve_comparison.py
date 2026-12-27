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
        if get(tab, 'tabName') not in ('MAIN', 'OSC'):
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

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--sdk', required=True, type=Path)
    parser.add_argument('--archive', required=True, type=Path)
    parser.add_argument('--out', required=True, type=Path)
    parser.add_argument('--host-parameters', required=True, type=int)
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
        candidate, receipt = prepare(ui, source)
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
