"""Verify the OSC table diagnostic preserves Path scopes and MAIN."""
import argparse
import copy
import json
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/'mpc-skin/scripts'))
import mpc_dense_skin
import mpc_scope_path_skin
import prepare_osc_curve_comparison as comparison

get = comparison.get


class OscTableIsolationTests(unittest.TestCase):
    def fixture(self):
        source = json.loads((ROOT/'mpc/Virion/skins/TUI.json').read_text(), object_pairs_hook=ui.Obj)
        parameters = json.loads((ROOT/'mpc/Virion/parameters.json').read_text())
        mpc_dense_skin.install(ui, source, parameters, [None]*100)
        mpc_scope_path_skin.install(ui, source, parameters)
        return source

    def definitions(self, source):
        return {get(row, 'key'): get(row, 'value') for row in
                get(get(get(source, 'pageData'), 'componentDefinitions'), 'localComponentDefinitions')}

    def test_exact_two_definitions_and_preserved_scope_paths(self):
        source = self.fixture()
        original = copy.deepcopy(source)
        candidate, receipt = comparison.prepare_osc_table_isolation(ui, source)
        self.assertEqual(source, original)
        self.assertTrue(receipt['exact_inverse'])
        self.assertEqual(receipt['osc_scope_paths_preserved'], 288)
        before = get(source, 'pageData');after = get(candidate, 'pageData')
        for key in ('tabs', 'replacementStrings'):
            self.assertEqual(get(before, key), get(after, key))
        old = self.definitions(source);new = self.definitions(candidate)
        targets = {f'NativeWavetableSurfaceEditorDetail{osc}' for osc in range(2)}
        self.assertEqual({key for key in old if old[key] != new[key]}, targets)
        for key in targets:
            nodes = get(new[key], 'componentsData')
            self.assertEqual(len(nodes), 1)
            self.assertEqual(get(get(nodes[0], 'componentData'), 'type'), 'NativeGraphReadOnlyShield')
            self.assertIn(nodes[0], get(old[key], 'componentsData'))
        self.assertEqual(json.loads(ui.dump_json(candidate), object_pairs_hook=ui.Obj), candidate)

    def test_interactive_descendant_is_rejected(self):
        source = self.fixture()
        nodes = get(self.definitions(source)['NativeWavetableSurfaceEditorDetail0'], 'componentsData')
        nodes.append(ui.entry('Unexpected editable control', 'Knob', ui.obj(('version', 1)),
                              '0 0 20 20', 'Yes', 'Show', 'Always'))
        with self.assertRaisesRegex(ValueError, 'Unexpected plot descendant'):
            comparison.prepare_osc_table_isolation(ui, source)

    def test_shared_main_definition_is_rejected(self):
        source = self.fixture();tabs = get(get(source, 'pageData'), 'tabs')
        main = next(tab for tab in tabs if get(tab, 'tabName') == 'MAIN')
        get(get(main, 'componentDefinition'), 'componentsData').append(ui.entry(
            'Shared editor surface', 'NativeWavetableSurfaceEditorDetail0', ui.obj(('version', 1)),
            '0 0 385 204', 'No', 'Show', 'Always'))
        with self.assertRaisesRegex(ValueError, 'shared with another tab'):
            comparison.prepare_osc_table_isolation(ui, source)

    def test_partial_scope_profile_and_repeated_transform_are_rejected(self):
        source = self.fixture()
        candidate, _ = comparison.prepare_osc_table_isolation(ui, source)
        with self.assertRaisesRegex(ValueError, 'Unexpected OSC table structure'):
            comparison.prepare_osc_table_isolation(ui, candidate)
        osc = next(tab for tab in get(get(source, 'pageData'), 'tabs')
                   if (get(tab, 'fnKeyIndex'), get(tab, 'fnKeySubIndex')) == (1, 0))
        nodes = get(get(osc, 'componentDefinition'), 'componentsData')
        nodes[:] = [n for n in nodes if get(get(n, 'componentData'), 'name') != 'Source 1 Path interval 0']
        with self.assertRaisesRegex(ValueError, 'requires all 288'):
            comparison.prepare_osc_table_isolation(ui, source)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--sdk', type=Path, required=True)
    args, remaining = parser.parse_known_args()
    sys.path.insert(0, str(args.sdk/'tools'))
    import gen_ui as ui
    unittest.main(argv=[sys.argv[0], *remaining])
