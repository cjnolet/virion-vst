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
        by_id = {p['id']:i for i,p in enumerate(parameters)}
        aliases = graphics.native_mpc_parameter_aliases(parameters)
        scope_name = re.compile(r'Source ([1-3]) scope [0-9]+')
        path_name = re.compile(r'Source ([1-3]) Path interval [0-9]+')
        checked = set()
        for old, new in zip(get(before, 'tabs'), get(after, 'tabs'), strict=True):
            if get(old, 'fnKeyIndex') != 1:
                self.assertEqual(old, new)
                continue
            self.assertEqual(get(old, 'tabName'), get(new, 'tabName'))
            old_nodes = get(get(old, 'componentDefinition'), 'componentsData')
            nodes = get(get(new, 'componentDefinition'), 'componentsData')

            def matching(node, pattern):
                return pattern.fullmatch(get(get(node, 'componentData'), 'name', ''))

            sources = {int(match[1])-1 for node in old_nodes
                       if (match := matching(node, scope_name))}
            self.assertTrue(checked.isdisjoint(sources))
            self.assertEqual([n for n in old_nodes if not matching(n, scope_name)],
                             [n for n in nodes if not matching(n, path_name)])
            self.assertEqual(sum(bool(matching(node, path_name)) for node in nodes),
                             len(sources)*scope.INTERVALS)
            for osc in sorted(sources):
                old_paths = [n for n in old_nodes
                             if (match := matching(n, scope_name)) and int(match[1])-1 == osc]
                paths = [n for n in nodes
                         if (match := matching(n, path_name)) and int(match[1])-1 == osc]
                self.assertEqual(len(paths), scope.INTERVALS)
                old_bounds = get(old_paths[0], 'bounds')
                left, top, cell_width, plot_height = map(int, get(old_bounds, 'bounds').split())
                step = (cell_width-1)//3
                centered_left = left+(step-scope.STEP)*scope.INTERVALS//2
                centered_top = top+(plot_height-scope.HEIGHT)//2
                for point, node in enumerate(paths):
                    with self.subTest(source=osc+1, interval=point):
                        component = get(node, 'componentData')
                        self.assertEqual(get(component, 'name'), f'Source {osc+1} Path interval {point}')
                        self.assertEqual(get(component, 'type'), 'Path')
                        data = get(component, 'data')
                        layer, sample = divmod(point, graphics.NATIVE_TABLE_POINTS)
                        index = by_id[graphics.native_table_key(osc, layer, sample)]
                        self.assertEqual(get(data, 'handleName'), f'Parameter {aliases.get(index,index)}')
                        self.assertFalse(get(data, 'drawPath'))
                        bounds = get(node, 'bounds')
                        self.assertEqual(tuple(map(int, get(bounds, 'bounds').split())),
                                         (centered_left+scope.STEP*point-scope.PADDING, centered_top,
                                          scope.STEP+2*scope.PADDING, scope.HEIGHT))
                        self.assertEqual(get(bounds, 'additionalInvalidatingHandles'),
                                         get(old_bounds, 'additionalInvalidatingHandles'))
            checked.update(sources)
        self.assertEqual(checked, {0, 1, 2})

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
