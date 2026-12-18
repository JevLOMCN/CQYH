import unittest,tempfile,json,csv,io,struct
from pathlib import Path
from audit_settings import table,sha
from stage_settings import build,serialize,KEYS
from validate_references import validate
from stage_portals import Terrain,point
from validate_scalars import validate as validate_scalars
class SyncTests(unittest.TestCase):
 def setUp(self):
  self.temp=tempfile.TemporaryDirectory();self.root=Path(self.temp.name)
 def tearDown(self):self.temp.cleanup()
 def write(self,p,text):p.parent.mkdir(parents=True,exist_ok=True);p.write_text(text,encoding='utf-8');return p
 def test_client_csv_and_native_literal_quotes(self):
  p=self.write(self.root/'client.txt','ID\tName\tRequireClass\nBoth\tBoth\tBoth\n1\t"新物品"\t"clsWarrior,clsMage"\n')
  self.assertEqual(table(p,True)['rows'][0],['1','新物品','clsWarrior,clsMage'])
  p=self.write(self.root/'native.txt','ID\tName\n1\t"未配对引号\n2\t第二行\n')
  self.assertEqual(len(table(p)['rows']),2)
  result=serialize(table(p));self.assertIn(b'2\t',result)
 def test_explicit_composite_keys(self):
  self.assertEqual(KEYS['circle_quest.txt'],['CircleID','GroupID','Level','CircleNum'])
  self.assertEqual(KEYS['doodad.txt'],['ID'])
  self.assertEqual(KEYS['spell_var.txt'],['ID','RuneSlotID','Level'])
 def test_native_logic_preserved_and_client_fields_updated(self):
  c=self.root/'client';n=self.root/'native';o=self.root/'out';c.mkdir();(n/'script').mkdir(parents=True)
  p=self.write(n/'setting/spell.txt','Index\tPackageFolder\tSpellCommonAttribute.ID\tSpellCommonAttribute.OnPrepare\tClientName\nspell.one\tNativePackage\t1001\t17\t旧名称\n')
  self.write(c/'spell.txt','Index\tPackageFolder\tSpellCommonAttribute.ID\tSpellCommonAttribute.OnPrepare\tClientName\nClient\tN/A\tBoth\tServer\tClient\nspell.one\tClientPackage\t1001\t17280\t新名称\n')
  original=p.read_bytes();build(c,n,o);r=table(o/'commonconfig/setting/spell.txt')['rows'][0]
  self.assertEqual(r,['spell.one','NativePackage','1001','17','新名称']);self.assertEqual(p.read_bytes(),original)
 def test_shop_without_identity_is_not_guessed(self):
  c=self.root/'client';n=self.root/'native';o=self.root/'out';c.mkdir();(n/'script').mkdir(parents=True)
  p=self.write(n/'setting/shop.txt','ShopID\tItemID\tCostValue1\n1\t100\t10\n')
  self.write(c/'shop.txt','ForceBind\tFitClass\tConfirmBuy\nBoth\tBoth\tBoth\n0\t127\t0\n');build(c,n,o)
  self.assertEqual((o/'commonconfig/setting/shop.txt').read_bytes(),p.read_bytes())
  report=json.loads((o/'alignment.json').read_text(encoding='utf-8'));self.assertEqual(report['tables'][0]['status'],'requires_backend_mapping')
 def test_reference_rollback_and_new_row_pruning(self):
  n=self.root/'native';c=self.root/'candidate';n.mkdir();c.mkdir()
  text='ID\tName\tSpellID\n1\t原物品\t0\n'
  self.write(n/'item.txt',text);self.write(c/'item.txt','ID\tName\tSpellID\n1\t错误引用\t999\n2\t新增错误\t999\n')
  r=validate(n,c,self.root/'report',True)
  self.assertEqual(r['introducedMissingReferences'],0);self.assertEqual(table(c/'item.txt')['rows'],table(n/'item.txt')['rows'])
 def test_coordinate_transform_known_origin(self):
  self.assertEqual(point(0,0,10),[131072*1024,0,10*1024])
 def test_phx_uses_upper_floor_height_and_layer_chain(self):
  raw=bytearray(20+256*32+256*4);struct.pack_into('<IIiiI',raw,0,0x70687978,10,4,4,1)
  zone=bytearray(97+3*16);struct.pack_into('<HH',zone,0,0,0);struct.pack_into('<16H',zone,4,*([1]*16));struct.pack_into('<i',zone,36,2)
  struct.pack_into('<4I',zone,97+16,2,0,0,(100<<12)|10);struct.pack_into('<4I',zone,97+32,0,0,0,(200<<12)|150)
  p=self.root/'ground.phx';p.write_bytes(raw+zone);ground=Terrain(p)
  self.assertEqual(ground.sample([64*1024,64*1024,1600*1024])['groundHeight'],1600)
  self.assertEqual(ground.sample([64*1024,64*1024,3200*1024])['groundHeight'],3200)
 def test_unsupported_modifier_does_not_mix_old_key_with_new_params(self):
  c=self.root/'client';n=self.root/'native';o=self.root/'out';c.mkdir();(n/'script').mkdir(parents=True)
  p=self.write(n/'setting/attribute.txt','AttributeID\tKey\tParam1\tParam2\n1\tcmi_A\tcatPhyAtk\t1\n')
  self.write(c/'attribute.txt','AttributeID\tKey\tParam1\tParam2\nBoth\tBoth\tBoth\tBoth\n1\tcmi_385\tcatPhyAtk\t99\n');build(c,n,o)
  self.assertEqual((o/'commonconfig/setting/attribute.txt').read_bytes(),p.read_bytes())
 def test_native_integer_does_not_accept_multi_value_client_cost(self):
  n=self.root/'native';c=self.root/'candidate';n.mkdir();c.mkdir()
  self.write(n/'item.txt','ID\tName\tWeight\n1\t原物品\t10\n');self.write(c/'item.txt','ID\tName\tWeight\n1\t新值\t10,20\n')
  repo=Path(__file__).resolve().parents[3]
  result=validate_scalars(repo,n,c,self.root/'report',True)
  self.assertEqual(len(result['incompatibleRows']),1);self.assertEqual(table(c/'item.txt')['rows'],table(n/'item.txt')['rows'])
if __name__=='__main__':unittest.main()
