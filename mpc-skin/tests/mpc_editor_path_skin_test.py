"""Validate the opt-in editor geometry against the shipping skin structure."""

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
import mpc_editor_path_skin as paths
import mpc_graphics as graphics
import mpc_host_parameters as host
from mpc_navigation import get, put


def page(tui):
    return get(tui, 'pageData')


def definitions(tui):
    return {get(row, 'key'): get(row, 'value') for row in
            get(get(page(tui), 'componentDefinitions'), 'localComponentDefinitions')}


def tab_coordinate(tab):
    return get(tab, 'fnKeyIndex'), get(tab, 'fnKeySubIndex')


def name(node):
    return get(paths.component(node), 'name')


def kind(node):
    return get(paths.component(node), 'type')


def gates(node):
    return get(get(node, 'bounds'), 'additionalInvalidatingHandles', [])


class EditorPathTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.parameters = json.loads((ROOT/'mpc/Virion/parameters.json').read_text())
        cls.tui = json.loads((ROOT/'mpc/Virion/skins/TUI.json').read_text(), object_pairs_hook=ui.Obj)
        cls.links = json.loads((ROOT/'mpc/Virion/skins/Q-Links.json').read_text(), object_pairs_hook=ui.Obj)
        cls.by_id = {entry['id']: index for index, entry in enumerate(cls.parameters)}
        cls.aliases = graphics.native_mpc_parameter_aliases(cls.parameters)
        cls.dense = copy.deepcopy(cls.tui)
        mpc_dense_skin.install(ui, cls.dense, cls.parameters, [None]*100)
        cls.candidate = copy.deepcopy(cls.dense)
        paths.install(ui, cls.candidate, cls.parameters)

    def physical(self, identity):
        index = self.by_id[identity]
        return self.aliases.get(index, index)

    def carrier_id(self, osc, ordinal):
        return graphics.native_table_key(osc, *divmod(ordinal, graphics.NATIVE_TABLE_POINTS))

    def handle(self, identity):
        return f'Parameter {self.physical(identity)}'

    def assert_path(self, node, identity, bounds, colour):
        self.assertEqual(kind(node), 'Path')
        self.assertEqual(paths.dimensions(node), bounds)
        self.assertEqual(gates(node), [])
        self.assertEqual(get(get(node, 'bounds'), 'acceptsHWFocus'), 'No')
        data = paths.component(node)
        self.assertEqual(get(get(data, 'data'), 'handleName'), self.handle(identity))
        self.assertEqual(get(get(data, 'data'), 'path'), '')
        self.assertTrue(get(get(data, 'data'), 'drawPath'))
        self.assertEqual(get(get(data, 'data'), 'colour'), colour)

    def test_paired_osc_shares_one_trace_across_modes(self):
        old = paths.editor_children(get(page(self.dense), 'tabs'), 'OSC')
        new = paths.editor_children(get(page(self.candidate), 'tabs'), 'OSC')
        old_defs, new_defs = definitions(self.dense), definitions(self.candidate)
        self.assertEqual([node for node in old if not re.fullmatch(r'Source [12] scope \d+', name(node))],
                         [node for node in new if not kind(node).startswith('CompactEditorOscillator')])
        for osc in range(2):
            number = osc+1
            name_key = f'CompactEditorOscillator{number}'
            mount, = [node for node in new if kind(node) == name_key]
            backdrop, = [node for node in old if name(node) == f'Source {number} waveform backdrop']
            self.assertEqual(paths.dimensions(mount), paths.dimensions(backdrop))
            self.assertEqual(gates(mount), [])
            self.assertTrue(get(new_defs[name_key], 'ignoreMousePresses'))
            surface = f'NativeWavetableSurfaceEditorDetail{osc}'
            self.assertEqual([node for node in paths.children(old_defs[surface])
                              if not kind(node).startswith('NativeWavetableFocus')],
                             paths.children(new_defs[surface]))
            self.assertIn('Dense wavetable reference', [name(node) for node in paths.children(new_defs[surface])])
            surface_root, = [node for node in new if kind(node) == surface]
            self.assertEqual(new.index(mount), new.index(surface_root)+1)
            trace = paths.children(new_defs[name_key])
            self.assertEqual(len(trace), paths.OSC_CHUNKS)
            for chunk, node in enumerate(trace):
                self.assert_path(node, self.carrier_id(osc, chunk), (0,0,580,204), paths.ACTIVE_COLOUR)

    def test_filter_banks_share_selector_and_keep_original_plot_clip(self):
        old = paths.editor_children(get(page(self.dense), 'tabs'), 'FILTER')
        new = paths.editor_children(get(page(self.candidate), 'tabs'), 'FILTER')
        old_defs, new_defs = definitions(self.dense), definitions(self.candidate)
        self.assertEqual([node for node in old if not kind(node).startswith('FilterResponse')],
                         [node for node in new if not kind(node).startswith('CompactEditorFilter')])
        selector = self.handle(self.carrier_id(0, paths.FILTER_SELECTOR_CARRIER))
        for channel in range(2):
            number = channel+1
            original_key = f'FilterResponse{channel}'
            name_key = f'CompactEditorFilter{number}'
            original, = [node for node in old if kind(node) == original_key]
            mount, = [node for node in new if kind(node) == name_key]
            self.assertEqual(paths.dimensions(mount), paths.dimensions(original))
            available = self.handle(f'visual.filter{channel}.available')
            self.assertEqual(gates(mount), [f'IndexedEnabling/1/2/{available}'])
            banks = paths.children(new_defs[name_key])
            self.assertEqual(len(banks), paths.FILTER_BANKS+1)
            shield = paths.children(old_defs[original_key])[-1]
            self.assertEqual(banks[-1], shield)
            for bank, node in enumerate(banks[:-1]):
                self.assertEqual(gates(node), [f'IndexedEnabling/{bank}/2/{selector}'])
                self.assertEqual(paths.dimensions(node), (0,0,434,112))
                trace = paths.children(new_defs[kind(node)])
                self.assertEqual(len(trace), paths.FILTER_CHUNKS)
                for chunk, part in enumerate(trace):
                    ordinal = paths.OSC_CHUNKS+bank*paths.FILTER_CHUNKS+chunk
                    self.assert_path(part, self.carrier_id(channel, ordinal), (0,0,434,112),
                                     paths.FILTER_COLOURS[channel])

    def test_main_osc3_controls_and_replacements_are_retained(self):
        old, new = page(self.dense), page(self.candidate)
        self.assertEqual(get(old, 'replacementStrings'), get(new, 'replacementStrings'))
        self.assertEqual([tab for tab in get(old, 'tabs') if tab_coordinate(tab) not in ((1,0), (2,0))],
                         [tab for tab in get(new, 'tabs') if tab_coordinate(tab) not in ((1,0), (2,0))])
        before, after = definitions(self.dense), definitions(self.candidate)
        changed = {key for key, item in before.items() if after[key] != item}
        self.assertEqual(changed, {'NativeWavetableSurfaceEditorDetail0', 'NativeWavetableSurfaceEditorDetail1'})
        used = {get(row, 'key') for row in host.reachable_definitions(new)}
        self.assertTrue(all(not key.startswith(('FilterResponse', 'NativeWavetableFocusEditorDetail'))
                            for key in used))

    def test_host_projection_preserves_prior_slots_and_appends_carriers(self):
        links = copy.deepcopy(self.links)
        skin = copy.deepcopy(self.dense)
        _, before = host.project(ui, skin, links, self.parameters, grouped=True)
        candidate_links = copy.deepcopy(self.links)
        skin = copy.deepcopy(self.candidate)
        _, after = host.project(ui, skin, candidate_links, self.parameters, grouped=True, prior_mapping=before)
        self.assertEqual(after[:len(before)], before)
        self.assertEqual(candidate_links, links)
        carriers = {self.by_id[self.carrier_id(osc, ordinal)] for osc in range(2)
                    for ordinal in range(paths.FILTER_SELECTOR_CARRIER)}
        carriers.add(self.by_id[self.carrier_id(0, paths.FILTER_SELECTOR_CARRIER)])
        self.assertCountEqual(after[len(before):], carriers)
        self.assertTrue(all(self.parameters[index].get('readonly') for index in carriers))

    def test_rejects_non_dense_or_already_transformed_input(self):
        ordinary = copy.deepcopy(self.tui)
        with self.assertRaisesRegex(ValueError, 'dense wavetable reference'):
            paths.install(ui, ordinary, self.parameters)
        self.assertEqual(ordinary, self.tui)
        installed = copy.deepcopy(self.candidate)
        with self.assertRaisesRegex(ValueError, 'already mounted'):
            paths.install(ui, installed, self.parameters)
        self.assertEqual(installed, self.candidate)

    def test_rejects_live_carrier_before_mutating_the_skin(self):
        input_skin = copy.deepcopy(self.dense)
        main, = [tab for tab in get(page(input_skin), 'tabs') if tab_coordinate(tab) == (0, 0)]
        main_children = paths.children(get(main, 'componentDefinition'))
        put(paths.component(main_children[0]), 'data',
            ui.obj(('handleName', self.handle(self.carrier_id(0, 0)))))
        original = copy.deepcopy(input_skin)
        with self.assertRaisesRegex(ValueError, 'overwrite an active or unpublished handle'):
            paths.install(ui, input_skin, self.parameters)
        self.assertEqual(input_skin, original)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--sdk', type=Path, required=True)
    args, remaining = parser.parse_known_args()
    sys.path.insert(0, str(args.sdk/'tools'))
    import gen_ui as ui
    unittest.main(argv=[sys.argv[0], *remaining])
