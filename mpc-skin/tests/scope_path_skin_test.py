"""Check the opt-in native OSC Path skin without changing the standard skin."""
import argparse
import copy
import json
from pathlib import Path
import re
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT/'mpc-skin/scripts'))
import mpc_dense_skin
import mpc_graphics as graphics
import mpc_host_parameters as host
import mpc_scope_path_skin as scope
from mpc_navigation import get


class ScopePathTests(unittest.TestCase):
    def fixture(self):
        tui = json.loads((ROOT/'mpc/Virion/skins/TUI.json').read_text(), object_pairs_hook=ui.Obj)
        parameters = json.loads((ROOT/'mpc/Virion/parameters.json').read_text())
        mpc_dense_skin.install(ui, tui, parameters, [None]*100)
        return tui, parameters

    def test_only_osc_waveform_nodes_change(self):
        tui, parameters = self.fixture()
        original = copy.deepcopy(tui)
        scope.install(ui, tui, parameters)
        before = get(original, 'pageData');after = get(tui, 'pageData')
        self.assertEqual(get(before, 'componentDefinitions'), get(after, 'componentDefinitions'))
        self.assertEqual(get(before, 'replacementStrings'), get(after, 'replacementStrings'))
        for old, new in zip(get(before, 'tabs'), get(after, 'tabs')):
            if get(old, 'tabName') != 'OSC':
                self.assertEqual(old, new)
                continue
            old_nodes = get(get(old, 'componentDefinition'), 'componentsData')
            nodes = get(get(new, 'componentDefinition'), 'componentsData')
            paths = [n for n in nodes if ' Path interval ' in get(get(n, 'componentData'), 'name', '')]
            self.assertEqual(len(paths), 288)
            by_id = {p['id']:i for i,p in enumerate(parameters)}
            aliases = graphics.native_mpc_parameter_aliases(parameters)
            for osc in range(3):
                cells = [n for n in paths if get(get(n, 'componentData'), 'name').startswith(f'Source {osc+1} ')]
                self.assertEqual(len(cells), 96)
                for point, node in enumerate(cells):
                    self.assertEqual(get(get(node, 'componentData'), 'type'), 'Path')
                    data = get(get(node, 'componentData'), 'data')
                    index = by_id[graphics.native_table_key(osc, point//25, point%25)]
                    self.assertEqual(get(data, 'handleName'), f'Parameter {aliases.get(index,index)}')
                    self.assertFalse(get(data, 'drawPath'))
                    _, y, width, height = map(int, get(get(node, 'bounds'), 'bounds').split())
                    self.assertEqual((y, width, height), (144,12,204))
            without_old = [n for n in old_nodes if not re.fullmatch(
                r'Source [1-3] scope [0-9]+', get(get(n, 'componentData'), 'name', ''))]
            self.assertEqual(without_old, [n for n in nodes if n not in paths])

    def test_ordinary_table_skin_is_rejected(self):
        tui = json.loads((ROOT/'mpc/Virion/skins/TUI.json').read_text(), object_pairs_hook=ui.Obj)
        parameters = json.loads((ROOT/'mpc/Virion/parameters.json').read_text())
        with self.assertRaisesRegex(ValueError, 'dense wavetable skin'):
            scope.install(ui, tui, parameters)

    def test_compact_projection_keeps_editable_slots_and_qlinks(self):
        baseline, parameters = self.fixture()
        candidate = copy.deepcopy(baseline)
        scope.install(ui, candidate, parameters)
        links = json.loads((ROOT/'mpc/Virion/skins/Q-Links.json').read_text(),
                           object_pairs_hook=ui.Obj)
        candidate_links = copy.deepcopy(links)
        _, old = host.project(ui, baseline, links, parameters)
        _, new = host.project(ui, candidate, candidate_links, parameters)
        self.assertEqual(len(old), len(new))
        self.assertEqual(links, candidate_links)
        for slot, canonical in enumerate(old):
            if canonical >= 0 and not parameters[canonical].get('readonly'):
                self.assertEqual(new[slot], canonical)
        by_id = {p['id']:i for i,p in enumerate(parameters)}
        for osc in range(3):
            for point in range(96):
                index = by_id[graphics.native_table_key(osc, point//25, point%25)]
                self.assertIn(index, new)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--sdk', type=Path, required=True)
    args, remaining = parser.parse_known_args()
    sys.path.insert(0, str(args.sdk/'tools'))
    import gen_ui as ui
    unittest.main(argv=[sys.argv[0], *remaining])
