"""Compare the staged renderer with shared curves and preserve unrelated UI."""
import argparse
import copy
import json
import os
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'mpc-skin/scripts'))
import mpc_native_curves as curves
import prepare_osc_curve_comparison as comparison


class CurveComparisonTests(unittest.TestCase):
    def fixture(self):
        definitions = []
        main = curves.cell(ui, definitions, 'Overview source 1 scope 0',
                           31, 200, 4, 240, [10, 11, 12, 13], 0, 'ffff304a')
        osc = curves.cell(ui, definitions, 'Source 1 scope 0',
                          31, 144, 4, 204, [10, 11, 12, 13], 0, 'ffff304a')
        control = curves.cell(ui, definitions, 'Filter response',
                              20, 150, 2, 236, [20, 21, 22, 23], 0, 'ffff304a')
        tabs = [ui.obj(('tabName', name), ('componentDefinition',
                    ui.component_definition([], nodes, '00000000')))
                for name, nodes in [('MAIN', [main]), ('OSC', [osc]), ('FILTER', [control])]]
        page = ui.obj(
            ('componentDefinitions', ui.obj(('localComponentDefinitions', definitions))),
            ('replacementStrings', [ui.obj(('key', 'Parameter 30'), ('value', ['m 0 0 l 1 1']))]),
            ('duplicate-key-fixture', ui.obj(('version', 1), ('version', 2))),
            ('tabs', tabs))
        return ui.obj(('pageData', page))

    def test_direct_samples_geometry_and_unrelated_tab(self):
        source = self.fixture()
        before = copy.deepcopy(source)
        candidate, receipt = comparison.prepare(ui, source)
        self.assertEqual(source, before, 'Preparation mutated the caller input')
        self.assertTrue(receipt['exact_inverse'])
        self.assertEqual(receipt['historical_cell_placements'], 2)
        get = comparison.get
        page = get(candidate, 'pageData')
        original_page = get(source, 'pageData')
        tabs = get(page, 'tabs')
        self.assertEqual(tabs[2], get(original_page, 'tabs')[2])
        definitions = get(get(page, 'componentDefinitions'), 'localComponentDefinitions')
        originals = get(get(original_page, 'componentDefinitions'), 'localComponentDefinitions')
        self.assertEqual(definitions[:len(originals)], originals)
        by_key = {get(item, 'key'): get(item, 'value') for item in definitions}
        for tab, height in zip(tabs[:2], (240, 204)):
            node = get(get(tab, 'componentDefinition'), 'componentsData')[0]
            key = get(get(node, 'componentData'), 'type')
            envelope = get(by_key[key], 'componentsData')[0]
            self.assertEqual(get(get(envelope, 'bounds'), 'bounds'), f'0 0 21 {height}')
            self.assertEqual(get(get(envelope, 'bounds'), 'boundsType'), 'Absolute')
            data = get(get(envelope, 'componentData'), 'data')
            self.assertEqual([get(data, field) for field in curves.LEVEL_KEYS],
                             ['Parameter 10', 'Parameter 11', 'Parameter 12', 'Parameter 13', 'Parameter 13'])
            self.assertEqual([get(data, field) for field in curves.TIME_KEYS], [curves.FIXED_TIME] * 4)
            self.assertEqual(len(get(get(node, 'handle remapping'), 'map')), 1)
        serialized = ui.dump_json(candidate)
        self.assertEqual(json.loads(serialized, object_pairs_hook=ui.Obj), candidate)

    def test_wavetable_group_keeps_dense_path_and_gate(self):
        source = self.fixture()
        get = comparison.get
        page = get(source, 'pageData')
        osc = get(get(get(page, 'tabs')[1], 'componentDefinition'), 'componentsData')
        path = ui.entry('Dense wavetable reference', 'Path', ui.obj(
            ('version', 1), ('handleName', 'Parameter 30'), ('path', ''),
            ('drawPath', False), ('colour', 'ff8493a7'), ('opacity', 1.0)),
            '0 0 385 204', 'No', 'Show', 'Always')
        original_path = copy.deepcopy(path)
        definitions = get(get(page, 'componentDefinitions'), 'localComponentDefinitions')
        definitions.append(ui.obj(('key', 'NativeWavetableSurfaceEditor0'), ('value',
            ui.component_definition([], [osc.pop(), path], '00000000'))))
        osc.append(ui.entry('Wavetable surface', 'NativeWavetableSurfaceEditor0',
            ui.obj(('version', 1), ('handleName', 'Data')), '20 144 385 204',
            'No', 'Show', 'Always', invalidating=['IndexedEnabling/1/2/Parameter 31']))
        candidate, _ = comparison.prepare(ui, source)
        cpage = get(candidate, 'pageData')
        cnode = get(get(get(cpage, 'tabs')[1], 'componentDefinition'), 'componentsData')[0]
        self.assertEqual(get(cnode, 'bounds'), get(osc[0], 'bounds'))
        definitions = {get(d, 'key'): get(d, 'value') for d in
                       get(get(cpage, 'componentDefinitions'), 'localComponentDefinitions')}
        group = definitions[get(get(cnode, 'componentData'), 'type')]
        self.assertEqual(get(group, 'componentsData')[1], original_path)
        self.assertEqual(get(cpage, 'replacementStrings'), get(page, 'replacementStrings'))

    def test_unknown_curve_geometry_is_rejected(self):
        source = self.fixture()
        get = comparison.get
        entries = get(get(get(source, 'pageData'), 'componentDefinitions'), 'localComponentDefinitions')
        envelope = get(get(entries[0], 'value'), 'componentsData')[0]
        comparison.put(get(envelope, 'bounds'), 'relativeBounds', '0, 0, parent.width, parent.height')
        with self.assertRaisesRegex(ValueError, 'Unrecognized curve geometry'):
            comparison.prepare(ui, source)

    def test_overlapping_cells_preserve_the_full_trace_and_cover_old_seams(self):
        get = comparison.get
        for direct in (False, True):
            source = self.fixture()
            page = get(source, 'pageData')
            definitions = get(get(page, 'componentDefinitions'), 'localComponentDefinitions')
            for tab, prefix, y, height in zip(get(page, 'tabs')[:2],
                    ('Overview source 1 scope', 'Source 1 scope'), (200, 144), (240, 204)):
                nodes = get(get(tab, 'componentDefinition'), 'componentsData')
                nodes[:] = [curves.cell(ui, definitions, f'{prefix} {point}',
                    31+point*4, y, 4, height, list(range(100+point, 104+point)),
                    0, 'ffff304a') for point in range(0, 96, 3)]
            if direct:
                source, _ = comparison.prepare(ui, source)
                page = get(source, 'pageData')
            before = copy.deepcopy(source)
            candidate, receipt = comparison.prepare_waveform_overlap(ui, source)
            self.assertEqual(source, before)
            self.assertTrue(receipt['exact_inverse'])
            self.assertEqual((receipt['old_waveform_cells'], receipt['new_waveform_cells']), (64, 96))
            new_page = get(candidate, 'pageData')
            self.assertEqual(get(new_page, 'tabs')[2], get(page, 'tabs')[2])
            self.assertEqual(get(new_page, 'replacementStrings'), get(page, 'replacementStrings'))
            old_definitions = get(get(page, 'componentDefinitions'), 'localComponentDefinitions')
            new_definitions = get(get(new_page, 'componentDefinitions'), 'localComponentDefinitions')
            self.assertEqual(new_definitions[:len(old_definitions)], old_definitions)
            by_key = {get(d, 'key'): get(d, 'value') for d in new_definitions}
            for tab in get(new_page, 'tabs')[:2]:
                nodes = get(get(tab, 'componentDefinition'), 'componentsData')
                self.assertEqual(len(nodes), 48)
                starts = []
                for node in nodes:
                    component = get(node, 'componentData')
                    point = int(get(component, 'name').split()[-1]);starts.append(point)
                    data = get(get(get(by_key[get(component, 'type')], 'componentsData')[0], 'componentData'), 'data')
                    self.assertEqual([get(data, field) for field in curves.LEVEL_KEYS],
                        [f'Parameter {100+point+offset}' for offset in (0, 1, 2, 3, 3)])
                    x, _, width, _ = map(int, get(get(node, 'bounds'), 'bounds').split())
                    self.assertEqual((x, width), (31+point*4, 13))
                    self.assertLessEqual(x+width, 31+385)
                self.assertEqual(starts[0], 0)
                self.assertEqual(starts[-1], 93)
                self.assertEqual({p for start in starts for p in range(start, start+4)}, set(range(97)))
                for boundary in range(3, 96, 3):
                    clearance = max(min(boundary-start, start+3-boundary)*4
                                    for start in starts if start < boundary < start+3)
                    self.assertGreaterEqual(clearance, 4,
                        'Every old join lies inside a complete stroke, beyond its two-pixel radius and antialiasing')
            with self.assertRaisesRegex(ValueError, 'refusing to compound'):
                comparison.prepare_waveform_overlap(ui, candidate)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--sdk', type=Path, default=os.environ.get('MPC_PLUGIN_SDK'), required=not os.environ.get('MPC_PLUGIN_SDK'))
    args, remaining = parser.parse_known_args()
    sys.path.insert(0, str(Path(args.sdk) / 'tools'))
    import gen_ui as ui
    unittest.main(argv=[sys.argv[0], *remaining])
