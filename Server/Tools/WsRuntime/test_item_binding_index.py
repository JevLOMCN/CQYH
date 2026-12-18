import tempfile,unittest
from pathlib import Path
from item_binding_index import binding_types,prepare
class BindingTests(unittest.TestCase):
    def test_real_enum_values_and_both_native_tables(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);settings=root/'bin/commonconfig/setting';settings.mkdir(parents=True)
            (settings/'item.txt').write_text('ID\tName\tBindType\nBoth\tBoth\tBoth\n0\t空\t0\n1\t药\t3\n2\t字\t10\n3\t物\t2\n4\t无\t\n5\t未知\t99\n',encoding='utf-16')
            (settings/'item_armor.txt').write_text('ID\tBindType\n6\t1\n',encoding='utf-8-sig')
            self.assertEqual(binding_types(settings),{1:3,2:10,3:2,4:0,6:1})
            self.assertEqual(prepare(root),5)
            self.assertEqual((root/'bin/item-bind-types.txt').read_text(),'1 3\n2 10\n3 2\n4 0\n6 1\n')
    def test_conflicting_tables_do_not_guess_a_binding_rule(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            for name,kind in [('item.txt',3),('item_armor.txt',2)]:
                (root/name).write_text('ID\tBindType\n9\t'+str(kind)+'\n')
            with self.assertRaisesRegex(ValueError,'Conflicting'):binding_types(root)
if __name__=='__main__':unittest.main()
