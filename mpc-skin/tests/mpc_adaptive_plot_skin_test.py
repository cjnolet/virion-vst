"""Validate adaptive graph placement and the stable MPC host projection."""

import argparse
import copy
import json
from pathlib import Path
import sys
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'mpc-skin/scripts'))
import mpc_adaptive_plot_skin as adaptive
import mpc_dense_skin as dense
import mpc_host_parameters as host
from mpc_navigation import get


class AdaptivePlotSkinTest(unittest.TestCase):
    def test_projection(self):
        project = ROOT / 'mpc/Virion'
        parameters = json.loads((project/'parameters.json').read_text())
        tui = json.loads((project/'skins/TUI.json').read_text(), object_pairs_hook=ui.Obj)
        links = json.loads((project/'skins/Q-Links.json').read_text(), object_pairs_hook=ui.Obj)
        table = [[.5] * 13 for _ in range(dense.DEFAULT_DEPTH_COUNT)]
        dense.install(ui, tui, parameters, [table] + [None] * 99, depth_count=dense.DEFAULT_DEPTH_COUNT)
        old_links = copy.deepcopy(links)
        _, scalar = host.project(ui, copy.deepcopy(tui), old_links, parameters, grouped=True)
        self.assertEqual(adaptive.install(ui, tui, parameters, [[.5] * 97] * 68), 146)
        skin, mapping = host.project(ui, tui, links, parameters, grouped=True,
                                     prior_mapping=scalar, retire_unused_plots=True)
        self.assertEqual(old_links, links)
        retired = {old for old, new in zip(scalar, mapping) if new < 0}
        self.assertGreater(len(retired), 400)
        self.assertTrue(all(parameters[index]['id'].startswith('visual.') for index in retired))
        self.assertTrue(all(old == new or new < 0 for old, new in zip(scalar, mapping)))
        page = get(skin, 'pageData')
        tabs = get(page, 'tabs')
        definitions = host.reachable_definitions(page)
        used = host.bindings(tabs) | host.bindings(definitions)
        self.assertTrue(all(mapping[index] >= 0 for index in used))
        self.assertEqual(len([k for k in definitions if get(k, 'key').startswith('AdaptiveFilter')]), 12)
        envelopes = 0
        for tab in tabs:
            for mount in adaptive.children(get(tab, 'componentDefinition')):
                if get(adaptive.component(mount), 'type', '').startswith('SharedADSREnvelope_'):
                    remaps = get(get(mount, 'handle remapping'), 'map')
                    self.assertEqual(sum(get(r, 'value', '').startswith('TabLimited/') for r in remaps), 5)
                    envelopes += 1
        self.assertEqual(envelopes, 6)

    def test_lfo_atlas_contains_full_outline(self):
        trace = adaptive.lfo_ribbon([0., 1.] * 48 + [0.])
        self.assertTrue(trace.startswith('m 0 380 l '))
        self.assertTrue(trace.endswith(' z'))
        self.assertIn('1152 383', trace)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--sdk', required=True, type=Path)
    args, rest = parser.parse_known_args()
    sys.path.insert(0, str(args.sdk/'tools'))
    import gen_ui as ui
    unittest.main(argv=[sys.argv[0], *rest])
