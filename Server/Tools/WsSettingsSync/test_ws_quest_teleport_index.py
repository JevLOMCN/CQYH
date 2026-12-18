import tempfile
import unittest
from pathlib import Path
import ws_quest_teleport_index as index

class QuestTeleportIndexTests(unittest.TestCase):
    def row(self, **fields):
        result = {'QuestTempID': '1445', 'QuestTeleportCan': '2', 'QuestTeleportCostID': '2326',
                  'QuestTeleportCostCnt': '1', 'FinishNpcNew': '6684', 'StartNPCNew': '6684', 'StartNPCMap': '142'}
        result.update(fields)
        return result

    def test_real_intro_destination_and_target_precedence(self):
        rows, blocked = index.records({1445:self.row()}, {1445:{}})
        self.assertEqual(rows, [(1445,2326,1,6684,142)])
        self.assertFalse(blocked)
        row = self.row(StartNPCNew='6683', StartNPCMap='999', QuestCompletedDescript='<#N:7777,999> then <#N:6684,142>')
        self.assertEqual(index.target(row), (6684,142))
        row = self.row(FinishNpcNew='0', **{'CheckKillNpc.CheckKillNpcNew1':'7200', 'CheckKillNpc.CheckKillNpcMap1':'143'})
        self.assertEqual(index.target(row), (7200,143))

    def test_in_progress_teleport_leads_to_kill_objective(self):
        kill = {'CheckKillNpc.CheckKillNpcNew1':'1093', 'CheckKillNpc.CheckKillNpcMap1':'187'}
        rows, _ = index.records({1822:self.row(QuestTempID='1822', QuestTeleportCan='1', FinishNpcNew='6842', **kill)}, {1822:{}})
        self.assertEqual(rows, [(1822,2326,1,1093,187)])
        rows, _ = index.records({1822:self.row(QuestTempID='1822', FinishNpcNew='6842', StartNPCNew='6842', StartNPCMap='187', **kill)}, {1822:{}})
        self.assertEqual(rows, [(1822,2326,1,6842,187)])

    def test_area_quest_uses_named_or_following_npc_on_navigation_map(self):
        area = dict(FinishNpcNew='0', StartNPCNew='6819', StartNPCMap='162')
        row = self.row(QuestDescript='去石墓四层找找<#N:6820,161>。', **area)
        self.assertEqual(index.target(row, {}), (6820,161))
        following = self.row(QuestTempID='1523', FinishNpcNew='0', StartNPCNew='0', StartNPCMap='0',
                             **{'CheckKillNpc.CheckKillNpcNew1':'919', 'CheckKillNpc.CheckKillNpcMap1':'144'})
        row = self.row(QuestDescript='深入<#Nav:MirDg03_shizilukou,144>矿道<#Nav/>', AutoStartNextID='1523', **area)
        self.assertEqual(index.target(row, {1523:following}), (919,144))
        elsewhere = self.row(QuestTempID='1668', FinishNpcNew='6793', StartNPCNew='0', StartNPCMap='0', QuestDescript='<#N:6793,147>')
        row = self.row(QuestDescript='前往<#Nav:Quest1685,203>祭祀场<#Nav/>', AutoStartNextID='1668', **area)
        self.assertEqual(index.target(row, {1668:elsewhere}), (6819,162))

    def test_missing_quest_bad_cost_and_missing_target_do_not_become_routes(self):
        self.assertEqual(index.records({1445:self.row()}, {})[0], [])
        for fields in ({'QuestTeleportCostCnt':'0'}, {'QuestTeleportCostCnt':'32768'},
                       {'QuestTeleportCostID':'0','QuestTeleportCostCnt':'1'},
                       {'FinishNpcNew':'0','StartNPCNew':'0'}):
            rows, blocked = index.records({1445:self.row(**fields)}, {1445:{}})
            self.assertEqual(rows, [])
            self.assertEqual(len(blocked), 1)
        self.assertEqual(index.records({1445:self.row(QuestTeleportCan='0',QuestTeleportCostID='0',QuestTeleportCostCnt='0')},{1445:{}})[0], [])
        self.assertEqual(index.records({1445:self.row(QuestTeleportCostID='0',QuestTeleportCostCnt='0')},{1445:{}})[0], [(1445,0,0,6684,142)])

    def test_provenance_validation_and_no_mutation(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            client, server, meta = (root/name for name in ('client.txt','server.txt','meta.txt'))
            row = self.row()
            client.write_text('\t'.join(row)+'\n'+'\t'.join(row.values())+'\n', encoding='utf-8')
            server.write_text('QuestTempID\n1445\n', encoding='utf-8')
            original = (client.read_bytes(),server.read_bytes())
            index.build(client,server,meta,root/'unused-for-plaintext.key')
            self.assertEqual(index.validate(client,server,meta), {'rows':1,'valid':True})
            self.assertEqual((client.read_bytes(),server.read_bytes()),original)
            text = meta.read_text('ascii')
            for bad in ('1445 2326 0 6684 142', '1445 0 1 6684 142', '1445 2326 1 0 142',
                        '1445 2326 1 6684 142 99', '1445 2326 1 6684 142\n1445 2326 1 6684 142'):
                meta.write_text('\n'.join(text.splitlines()[:3])+'\n'+bad+'\n', encoding='ascii')
                with self.assertRaises(ValueError):
                    index.validate(client,server,meta)
            meta.write_text(text,encoding='ascii')
            server.write_text('QuestTempID\n1445\n1446\n',encoding='utf-8')
            with self.assertRaises(ValueError):
                index.validate(client,server,meta)

if __name__ == '__main__':
    unittest.main()
