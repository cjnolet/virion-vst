"""Stable native MPC handles when unused UI carriers release their aliases."""
import copy
import importlib.util
import json
from pathlib import Path
import sys
import unittest

ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'mpc-skin/scripts'))
import mpc_graphics as graphics


class AliasAllocationTests(unittest.TestCase):
    def parameters(self):
        parameters=[dict(id=f'parameter.{i}') for i in range(graphics.NATIVE_MPC_PARAMETER_LIMIT)]
        for i in range(100,104):parameters[i]['retired']=True
        return parameters+[dict(id=name) for name in ('first','unused','third')]

    def test_released_hole_accepts_new_control_without_moving_existing_handles(self):
        parameters=self.parameters()
        original=graphics.native_mpc_parameter_aliases(parameters)
        for index,slot in original.items():parameters[index]['nativeMpcAlias']=slot
        parameters[-2]['nativeMpcAliasRequired']=False
        parameters.append(dict(id='new'))
        aliases=graphics.native_mpc_parameter_aliases(parameters)
        self.assertEqual(aliases[4096],original[4096])
        self.assertEqual(aliases[4098],original[4098])
        self.assertNotIn(4097,aliases)
        self.assertEqual(aliases[4099],original[4097])
        self.assertEqual(len(set(aliases.values())),len(aliases))

    def test_saved_state_needs_no_native_alias(self):
        parameters=self.parameters()
        parameters[-2]['nativeStorageOnly']=True
        aliases=graphics.native_mpc_parameter_aliases(parameters)
        self.assertNotIn(4097,aliases)

    def test_existing_schema_can_use_every_vacant_slot_without_moving_live_aliases(self):
        parameters=json.loads((ROOT/'mpc/Virion/parameters.json').read_text())
        original=graphics.native_mpc_parameter_aliases(parameters)
        for index,slot in original.items():parameters[index]['nativeMpcAlias']=slot
        free=len(graphics.native_mpc_parameter_alias_slots(parameters))-len(original)
        self.assertGreater(free,0)
        parameters.extend(dict(id=f'new.control.{i}') for i in range(free))
        aliases=graphics.native_mpc_parameter_aliases(parameters)
        self.assertTrue(all(aliases[index]==slot for index,slot in original.items()))
        self.assertEqual(len(aliases),len(graphics.native_mpc_parameter_alias_slots(parameters)))
        parameters.append(dict(id='one.control.too.many'))
        with self.assertRaisesRegex(ValueError,'exceed the retired'):
            graphics.native_mpc_parameter_aliases(parameters)

    def test_bad_pins_and_real_exhaustion_are_rejected(self):
        for pin in (0,4096,True,100.0):
            with self.subTest(pin=pin):
                parameters=self.parameters();parameters[-1]['nativeMpcAlias']=pin
                with self.assertRaisesRegex(ValueError,'Invalid pinned'):
                    graphics.native_mpc_parameter_aliases(parameters)
        parameters=self.parameters()
        for parameter in parameters[-2:]:parameter['nativeMpcAlias']=100
        with self.assertRaisesRegex(ValueError,'Duplicate pinned'):
            graphics.native_mpc_parameter_aliases(parameters)
        parameters=self.parameters()+[dict(id='fourth'),dict(id='fifth')]
        with self.assertRaisesRegex(ValueError,'exceed the retired'):
            graphics.native_mpc_parameter_aliases(parameters)

    def test_schema_regeneration_preserves_pins_and_saved_name_words(self):
        spec=importlib.util.spec_from_file_location('virion_alias_schema',ROOT/'scripts/configure_mpc.py')
        schema=importlib.util.module_from_spec(spec);spec.loader.exec_module(schema)
        parameters=self.parameters()
        parameters[-2]['id']='ui.softKnob.customName.0.0'
        previous={parameters[i]['id']:slot for i,slot in graphics.native_mpc_parameter_aliases(parameters).items()}
        original_ids=[p['id'] for p in parameters]
        schema.configure_native_mpc_aliases(parameters,previous)
        self.assertEqual([p['id'] for p in parameters],original_ids)
        self.assertTrue(parameters[-2]['nativeStorageOnly'])
        self.assertTrue(parameters[-2]['hostHidden'])
        aliases=graphics.native_mpc_parameter_aliases(parameters)
        self.assertEqual(aliases,{4096:100,4098:102})
        first=copy.deepcopy(parameters)
        schema.configure_native_mpc_aliases(parameters,{parameters[i]['id']:slot for i,slot in aliases.items()})
        self.assertEqual(parameters,first)


if __name__=='__main__':unittest.main()
