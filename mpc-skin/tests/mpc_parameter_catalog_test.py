"""Check the actual VST index permutation, not optional display hints."""
import json
import copy
import importlib.util
from pathlib import Path
import sys
import unittest

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'mpc-skin/scripts'))
from mpc_graphics import native_mpc_parameter_aliases
from mpc_parameter_catalog import GROUPS, group, host_name


class ParameterCatalogTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.parameters=json.loads((ROOT/'mpc/Virion/parameters.json').read_text())
        cls.by_id={parameter['id']:parameter for parameter in cls.parameters}

    def test_visual_outputs_are_nonautomatable_and_absent_from_q_links(self):
        header=(ROOT/'mpc/Virion/src/Parameters.hpp').read_text().splitlines()
        declarations={line.split('("',1)[1].split('"',1)[0]:line for line in header
                      if 'plugin.addParam' in line and '("' in line}
        visuals=[p for p in self.parameters if p['id'].startswith('visual.')]
        self.assertTrue(visuals)
        for parameter in visuals:
            with self.subTest(identity=parameter['id']):
                self.assertTrue(parameter['readonly'])
                self.assertFalse(parameter.get('ui_control',False))
                self.assertNotIn('expression',parameter)
                self.assertIn('p.automatable=false',declarations[parameter['id']])
        aliases={slot:index for index,slot in native_mpc_parameter_aliases(self.parameters).items()}
        links=json.loads((ROOT/'mpc/Virion/skins/Q-Links.json').read_text())
        rows=[links['Program Mode Q-Links'],*(row['Q-Links'] for row in links['Screen Mode Q-Links']['map'])]
        for row in rows:
            for index in row.values():
                if index>=0:self.assertFalse(self.parameters[aliases.get(index,index)]['id'].startswith('visual.'))

    def test_generation_rejects_editable_visual_outputs(self):
        spec=importlib.util.spec_from_file_location('virion_schema',ROOT/'scripts/configure_mpc.py')
        schema=importlib.util.module_from_spec(spec);spec.loader.exec_module(schema)
        visual=next(i for i,p in enumerate(self.parameters) if p['id'].startswith('visual.'))
        for change in ({'readonly':False},{'ui_control':True},{'expression':'gain'}):
            with self.subTest(change=change):
                parameters=copy.deepcopy(self.parameters);parameters[visual].update(change)
                with self.assertRaisesRegex(ValueError,'must remain read-only and nonautomatable'):
                    schema.generate_header(parameters)

    def test_navigation_rejects_plot_q_link_targets(self):
        import mpc_navigation
        index=next(i for i,p in enumerate(self.parameters) if p['id'].startswith('visual.'))
        mappings=[[('Q-Links',[('Q-Link 1',index)])]]
        with self.assertRaisesRegex(ValueError,'cannot be a Q-Link target'):
            mpc_navigation.write_header(None,[{'kind':'grid'}],mappings,self.parameters)

    def test_compaction_rejects_aliased_plot_q_link_targets(self):
        sdk=Path(__import__('os').environ['MPC_PLUGIN_SDK']);sys.path.insert(0,str(sdk/'tools'))
        import gen_ui as ui
        import mpc_host_parameters as host
        def read(name):return json.loads((ROOT/'mpc/Virion/skins'/name).read_text(),object_pairs_hook=ui.Obj)
        aliases=native_mpc_parameter_aliases(self.parameters)
        visual=next(i for i in aliases if self.parameters[i]['id'].startswith('visual.'))
        for grouped in (False,True):
            links=read('Q-Links.json');program=host.get(links,'Program Mode Q-Links')
            program[0]=(program[0][0],aliases[visual])
            with self.assertRaisesRegex(ValueError,'cannot be a Q-Link target'):
                host.project(ui,read('TUI.json'),links,self.parameters,grouped=grouped)

    def test_soft_knobs_are_explicit_without_patch_names(self):
        for knob in range(3):
            parameter=self.by_id[f'ui.qlink.{8+knob}']
            self.assertEqual(host_name(parameter),f'Soft Knob {knob+1}')
            self.assertEqual(group(parameter),'Main')

    def test_every_section_has_its_intended_prefix(self):
        examples={'classic0.shape':'Osc 1','wavetable1.position':'Osc 2',
                  'oscillator3Level':'Osc Mixer','fmAmount':'Osc FM','cutoffHz':'Filter 1',
                  'amplitude.attack':'Env Amp','lfo0.rateHz':'LFO 1',
                  'arpeggiator.mode':'Arp','effects.delayMix':'FX Delay'}
        for identity,prefix in examples.items():
            parameter=self.by_id[identity]
            self.assertTrue(host_name(parameter).startswith(prefix+' '),identity)
            self.assertEqual(group(parameter),prefix.split()[0])
        for identity,category in {'gain':'Main','tiModulation.slot0.amount0':'Matrix',
                                  'keyMode':'Settings','browser.previous':'Presets'}.items():
            self.assertEqual(group(self.by_id[identity]),category)

    def test_legacy_macros_are_internal_and_patch_pan_keeps_its_skin_name(self):
        for name in ('Attack','Brightness','Character','Movement','Release','Resonance','Space','Width'):
            with self.subTest(name=name):
                parameter=self.by_id['macro.'+name.lower()]
                self.assertTrue(parameter['hostHidden'])
                self.assertTrue(parameter['readonly'])
        pan=self.by_id['pan']
        self.assertEqual(pan['name'],'Pan')
        self.assertEqual(host_name(pan),'Patch Pan')
        self.assertEqual(group(pan),'Main')

    def test_legacy_interpolation_switches_and_pickers_are_internal(self):
        for osc in range(3):
            switch=f'wavetable{osc}.interpolate'
            for identity in (switch,*(f'ui.choice.{switch}.{part}' for part in ('open','page','cursor','confirm'))):
                with self.subTest(identity=identity):
                    self.assertTrue(self.by_id[identity]['hostHidden'])
                    self.assertTrue(self.by_id[identity]['readonly'])

    def test_real_project_profile_rewrites_all_numeric_bindings(self):
        sdk=Path(__import__('os').environ['MPC_PLUGIN_SDK'])
        sys.path.insert(0,str(sdk/'tools'))
        import gen_ui as ui
        import mpc_host_parameters as host
        def read(path):return json.loads(path.read_text(),object_pairs_hook=ui.Obj)
        skins=ROOT/'mpc/Virion/skins'
        aliases=native_mpc_parameter_aliases(self.parameters)
        canonical_for_slot={slot:index for index,slot in aliases.items()}
        by_id={parameter['id']:index for index,parameter in enumerate(self.parameters)}

        def maps(links):
            links=dict(links)
            screens={}
            for row in dict(links['Screen Mode Q-Links'])['map']:
                screen=dict(row)
                page=(screen['Tab'],screen['SubTab'])
                self.assertNotIn(page,screens)
                screens[page]=(screen['Bank Direction'],dict(screen['Q-Links']))
            return dict(links['Program Mode Q-Links']),screens

        def canonical_links(links,decode):
            return {key:decode(slot) if slot>=0 else -1 for key,slot in links.items()}

        program, screens=maps(read(skins/'Q-Links.json'))
        def source_index(slot):return canonical_for_slot.get(slot,slot)
        expected_program=canonical_links(program,source_index)
        expected_screens={page:(direction,canonical_links(links,source_index))
                          for page,(direction,links) in screens.items()}
        soft_knobs=[by_id[f'ui.qlink.{8+knob}'] for knob in range(3)]
        row_categories=[by_id[f'visual.browserRowCategory.{row}'] for row in range(7)]
        favorite_controls=[by_id['browser.favoritesFilter'],by_id['visual.browserFavorite']]
        category_selection=[by_id[f'visual.browserCategorySelected.{bit}'] for bit in range(24)]

        for grouped in (True,False):
            with self.subTest(grouped=grouped):
                links=read(skins/'Q-Links.json')
                projected,mapping=host.project(ui,read(skins/'TUI.json'),links,self.parameters,grouped=grouped)
                bound=[index for index in mapping if index>=0]
                self.assertEqual(len(bound),len(set(bound)))
                self.assertLessEqual(len(mapping),4096)
                self.assertEqual(mapping[0],0)
                if grouped:
                    self.assertEqual(len(bound),len(mapping))
                    appended=row_categories+favorite_controls+category_selection
                    self.assertEqual(mapping[-len(appended):],appended)
                    existing=mapping[:-len(appended)]
                    sections=[GROUPS.index(group(self.parameters[index])) for index in existing]
                    self.assertEqual(sections,sorted(sections))
                    for section in set(sections):
                        names=[host_name(self.parameters[index]).casefold() for index,item in zip(existing,sections)
                               if item==section and index!=0]
                        self.assertEqual(names,sorted(names))
                self.assertFalse(any(self.parameters[index].get('retired') or
                                     self.parameters[index].get('hostHidden') for index in bound))
                self.assertTrue(set(category_selection)<=set(bound))
                for osc in (0,1):
                    self.assertIn(by_id[f'wavetable{osc}.sharpness'],bound)
                for handle in host.bindings(projected):self.assertLess(handle,len(mapping))

                program,screens=maps(links)
                for row in [program,*(slots for _,slots in screens.values())]:
                    for index in row.values():
                        self.assertTrue(index==-1 or 0<=index<len(mapping))
                        if index>=0:self.assertFalse(self.parameters[mapping[index]]['id'].startswith('visual.'))
                actual_program=canonical_links(program,mapping.__getitem__)
                actual_screens={page:(direction,canonical_links(slots,mapping.__getitem__))
                                for page,(direction,slots) in screens.items()}
                self.assertEqual(actual_program,expected_program)
                self.assertEqual(actual_screens,expected_screens)

                main_direction, main_slots=actual_screens[(1,1)]
                self.assertEqual(main_direction,'Row')
                for row in (main_slots,actual_program):
                    self.assertEqual([row[f'Q-Link {slot}'] for slot in range(1,4)],soft_knobs)


if __name__=='__main__':unittest.main()
