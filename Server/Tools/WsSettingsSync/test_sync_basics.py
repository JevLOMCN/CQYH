import unittest
from sync_basics import seven_classes,load,dump

class BasicsTests(unittest.TestCase):
    def test_universal_only_gets_seventh_class(self):
        self.assertTrue(seven_classes('clsWarrior,clsMage,clsRogue,clsArcher,clsTaoist,clsSpear').endswith(',clsSorcerer'))
        for value in ('clsSorcerer','clsWarrior','clsMage','0','clsWarrior,clsMage'):
            self.assertEqual(value,seven_classes(value))
    def test_named_quest_index_is_not_mistaken_for_header(self):
        t=load('Index\tQuestTempID\tQuestName\nBoth\tBoth\tBoth\nMapA.quest\t1441\t苏醒\n'.encode('utf-8-sig'))
        self.assertEqual(len(t[2]),1)
        self.assertEqual(t[2][0]['QuestTempID'],'1441')
    def test_native_physical_rows_and_chinese(self):
        t=load('ID\tName\nBoth\tBoth\n1\t妖师\n'.encode('utf-16'))
        t[2][0]['Name']='妖师\n测试'
        self.assertEqual(load(dump(t))[2][0]['Name'],'妖师<Br>测试')
    def test_literal_quotes_are_escaped_for_native_quote_scanner(self):
        t=(['ID','Script'],[],[{'ID':'1','Script':'UseItem(1,"测试")'}],'utf-16')
        raw=dump(t)
        self.assertIn('"UseItem(1,""测试"")"',raw.decode('utf-16'))
        self.assertEqual(load(raw)[2],t[2])

if __name__=='__main__':unittest.main()
