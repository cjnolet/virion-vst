"""Synthetic receiver-resource validation; contains no original firmware data."""
from pathlib import Path
import struct
import sys
import unittest

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'research'))
import extract_control_receivers as receivers


class ReceiverExtraction(unittest.TestCase):
    def fixture(self):
        memory={'P':{},'EXTERNAL':{0x51a10:0x47da00,0x51a15:0x07e08f,
            0x51af0:0x224f00,0x51af2:0x4fc0b,0x51afc:0x0a718e,0x51afb:0}}
        data=memory['EXTERNAL']
        for ordinal in range(512):
            callback=0x70000+4*(ordinal%16)
            data[0x47b51+2*ordinal]=(ordinal%128)<<16
            data[0x47b52+2*ordinal]=callback
            data[callback]=0 if ordinal%16==0 else 1
        data[0x47b52+2*153]=0x51afb
        return memory

    def test_complete_binding_and_binary(self):
        rows=receivers.recover(self.fixture());self.assertEqual(len(rows),512)
        self.assertEqual(len({r['descriptor'] for r in rows}),512)
        self.assertLess(len({r['callback'] for r in rows}),512)
        self.assertFalse(any(r['special_descriptor'] for r in rows))
        self.assertFalse(rows[153]['eligible'])
        binary=receivers.resource(rows);self.assertEqual(len(binary),32+512*8)
        self.assertEqual(struct.unpack_from('<8I',binary),receivers.HEADER)

    def test_missing_program_word(self):
        memory=self.fixture();del memory['EXTERNAL'][0x70004]
        with self.assertRaisesRegex(ValueError,'Incomplete'):receivers.recover(memory)

    def test_wrong_dispatcher_layout(self):
        memory=self.fixture();memory['EXTERNAL'][0x51a15]=0
        with self.assertRaisesRegex(ValueError,'instruction layout'):receivers.recover(memory)

    def test_wrong_mode_receiver(self):
        memory=self.fixture();memory['EXTERNAL'][0x51afb]=1
        with self.assertRaisesRegex(ValueError,'mode receiver'):receivers.recover(memory)

    def test_out_of_order_binary_rejected(self):
        rows=receivers.recover(self.fixture());rows[0],rows[1]=rows[1],rows[0]
        with self.assertRaisesRegex(ValueError,'canonical'):receivers.resource(rows)


if __name__=='__main__':unittest.main()
