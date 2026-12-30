"""Private-table format checks with artificial values only."""
from pathlib import Path
import struct
import sys
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'research'))
import extract_filterbank_xfade as xfade

class XFadeExtraction(unittest.TestCase):
    def fixture(self):
        external={0x5ba46:0x5ba4c,0x5aba4:0x5abaa,0x5abd4:0x5abda,0x5bb8f:0x5bb95,
                  0x5d773:1,0x5ab3b:2,0x5ab3c:3,0x5ab3d:4,0x5d772:5}
        for start,count in ((0x5a73f,65),(0x5bb36,34),(0x5d786,12)):
            external.update({start+i:i for i in range(count)})
        for base in (0x5d786,0x5d78a,0x5d78e):external[base]=2
        return dict(EXTERNAL=external,X={0x1e71:6,0x1f04:7,0x1f16:8})

    def test_private_resource_has_exact_layout(self):
        data=xfade.control_tables(self.fixture())
        self.assertEqual(len(data),383)
        self.assertEqual(struct.unpack('<8I',data[:32]),(0x54434656,1,117,65,34,3,3,0))
        self.assertEqual([int.from_bytes(data[32+i*3:35+i*3],'little') for i in range(9)],
                         [6,7,8,1,2,2,3,4,5])

    def test_changed_helper_rejected(self):
        memory=self.fixture();memory['EXTERNAL'][0x5abd4]=123
        with self.assertRaisesRegex(ValueError,'anchors'):xfade.control_tables(memory)

    def test_changed_shape_arity_rejected(self):
        memory=self.fixture();memory['EXTERNAL'][0x5d78a]=3
        with self.assertRaisesRegex(ValueError,'length'):xfade.control_tables(memory)

    def test_shape_table_plan_preserves_initializer_swap(self):
        text=xfade.plan(dict(nodes=[dict(descriptor=0x5ba46,kind='shape_table',args=[1,2,0xa70001])]))
        self.assertEqual(text,'5ba46 2 1 73000\n')

if __name__=='__main__':unittest.main()
