from pathlib import Path
import tempfile, unittest, struct
from rebuild_chains import rebuild, read_table, PREFIX, STRIDE

REPO = Path(__file__).resolve().parents[2]
ORIGINAL = REPO/'NewServer/bin/commonconfig/setting'
CURRENT = Path('D:/1.05/server-runtime-ws/bin/commonconfig/setting')

class RebuildTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp = tempfile.TemporaryDirectory()
        cls.output = Path(cls.tmp.name)/'first'
        cls.report = rebuild(CURRENT, ORIGINAL, cls.output)
        cls.rows = read_table(cls.output/'spell.txt')[1]
        cls.by_key = {(r[PREFIX+'ID'],r[PREFIX+'RuneSlotID']):r for r in cls.rows}

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def test_non_sorcerer_and_verified_starters_preserved(self):
        before = read_table(CURRENT/'spell.txt')[1]
        changed = {(str(c['id']),str(c['rune'])) for c in self.report['changes']}
        for old, new in zip(before,self.rows):
            if (old.get(PREFIX+'ID'), old.get(PREFIX+'RuneSlotID')) not in changed:
                for key,value in old.items():
                    if key.startswith('ClientCommonAttribute.') or key.endswith('Description'):
                        value=value.replace('\r\n','<Br>').replace('\r','<Br>').replace('\n','<Br>').replace('\t',' ')
                    self.assertEqual(value,new.get(key),(old.get('Index'),key))
        self.assertEqual(len(before),len(self.rows))

    def test_channels_repeat_for_all_runes(self):
        for sid, runes in ((3202,range(5)),(3209,range(4))):
            for rune in runes:
                row=self.by_key[str(sid),str(rune)]
                self.assertNotEqual('0',row[PREFIX+'OnCast'])
                self.assertEqual('0',row[PREFIX+'OnExCast1'])
                self.assertEqual('1000',row[PREFIX+'Interval'])
                self.assertEqual('0',row[PREFIX+'PrepareType'])

    def test_projectile_children_and_progression(self):
        progress=read_table(self.output/'spell_progress.txt')[1]
        for rune in range(4):
            for sid in (32010+2*rune,32011+2*rune):
                row=self.by_key[str(sid),'0']
                self.assertNotEqual('0',row[PREFIX+'OnCast'])
                self.assertEqual('0',row[PREFIX+'OnExCast1'])
                for parent in progress:
                    if parent['SpellID']=='3201' and parent['RuneSlot']==str(rune):
                        self.assertTrue(any(r['SpellID']==str(sid) and r['Level']==parent['Level'] and r['RuneSlot']=='0' for r in progress))

    def test_new_graph_links_and_parameter_kinds(self):
        raw=(self.output/'modifier_tree.mdf').read_bytes()
        n=struct.unpack_from('<i',raw,8)[0]
        self.assertEqual(len(raw),12+n*STRIDE)
        original_count=struct.unpack_from('<i',(CURRENT/'modifier_tree.mdf').read_bytes(),8)[0]
        for i in range(original_count,n):
            kind,parent,yes,no,next_node,key=struct.unpack_from('<6i',raw,12+i*STRIDE)
            self.assertIn(kind,(0,1,2))
            for link in (parent,yes,no,next_node):
                self.assertTrue(0<=link<n)
            for j in range(3):
                self.assertIn(struct.unpack_from('<i',raw,12+i*STRIDE+152+j*1028)[0],range(5))

    def test_rebuild_idempotent(self):
        second=Path(self.tmp.name)/'second'
        rebuild(self.output,ORIGINAL,second)
        for name in ('spell.txt','spell_var.txt','spell_progress.txt','modifier_tree.mdf','aura.txt','missile.txt'):
            self.assertEqual((self.output/name).read_bytes(),(second/name).read_bytes(),name)

    def test_original_chinese_variables_preserved(self):
        original=read_table(ORIGINAL/'spell_var.txt.1.05new')[1]
        staged=read_table(self.output/'spell_var.txt')[1]
        for row in original:
            if row.get('ID') in ('3201','32010','3202','3209'):
                clean={k:v.replace('\r\n','<Br>').replace('\r','<Br>').replace('\n','<Br>').replace('\t',' ') for k,v in row.items()}
                self.assertIn(clean,staged)

    def test_curse_has_reversible_original_aura_lifecycle(self):
        auras={r['TemplateID']:r for r in read_table(self.output/'aura.txt')[1]}
        raw=(self.output/'modifier_tree.mdf').read_bytes()
        for aid in ('32050','32051'):
            aura=auras[aid]
            self.assertEqual(aura['Type'],'53')
            self.assertEqual(aura['Duration'],'10000')
            self.assertEqual(aura['EffectValueX'],'1')
            self.assertEqual(aura['StackSameIdSameCaster'],'1')
            node=int(aura['OnAppendID'])
            self.assertEqual(struct.unpack_from('<i',raw,12+node*STRIDE+20)[0],4)

    def test_crystals_use_native_stacks_healing_and_timer_rollback(self):
        auras={r['TemplateID']:r for r in read_table(self.output/'aura.txt')[1]}
        raw=(self.output/'modifier_tree.mdf').read_bytes()
        for aid,cap in (('32041','3'),('32042','5')):
            aura=auras[aid]
            self.assertEqual(aura['MaxStackCount'],cap)
            self.assertEqual(aura['StackSameIdSameCaster'],'2')
            self.assertEqual(aura['EffectValueX'],'2')
            self.assertEqual(aura['Interval'],'3000')
        for rune in range(4):
            row=self.by_key['3204',str(rune)]
            timer=int(row[PREFIX+'OnEquip'])
            self.assertEqual(struct.unpack_from('<i',raw,12+timer*STRIDE+20)[0],26)
            self.assertEqual(struct.unpack_from('<i',raw,12+timer*STRIDE+152)[0],1)
            self.assertNotEqual(row[PREFIX+'OnUnEquip'],'0')

    def test_primary_missile_uses_same_damage_formula(self):
        for a,b in (('32010','32170'),('32011','32171')):
            self.assertEqual(self.by_key[a,'0'][PREFIX+'BeforeEffect'],self.by_key[b,'0'][PREFIX+'BeforeEffect'])

    def test_position_casts_scan_at_real_cast_event(self):
        raw=(self.output/'modifier_tree.mdf').read_bytes()
        for sid in ('3208','3210'):
            for rune in range(4):
                row=self.by_key[sid,str(rune)]
                node=int(row[PREFIX+'OnCast'])
                self.assertEqual(struct.unpack_from('<i',raw,12+node*STRIDE+20)[0],5)
                if sid=='3208':
                    ground=struct.unpack_from('<i',raw,12+node*STRIDE+12)[0]
                    self.assertEqual(struct.unpack_from('<i',raw,12+ground*STRIDE+20)[0],70)
                self.assertEqual(row[PREFIX+'OnExCast1'],'0')
                self.assertEqual(row[PREFIX+'ExCastTime1'],'400')

    def test_soul_puncture_has_dot_snapshot_speed_and_expiry(self):
        auras={r['TemplateID']:r for r in read_table(self.output/'aura.txt')[1]}
        raw=(self.output/'modifier_tree.mdf').read_bytes()
        for rune in range(4):
            aura=auras[str(32100+rune)]
            self.assertEqual((aura['Type'],aura['Duration'],aura['Interval'],aura['AttackType']),('50','5000','1000','2'))
            node=int(aura['OnAppendID'])
            for key in (239,4,4):
                self.assertEqual(struct.unpack_from('<i',raw,12+node*STRIDE+20)[0],key)
                node=struct.unpack_from('<i',raw,12+node*STRIDE+16)[0]
            self.assertEqual(node,0)
            self.assertNotEqual(self.by_key['3210',str(rune)][PREFIX+'AfterEffect'],'0')

    def test_original_direct_damage_callbacks_not_lost_in_excast(self):
        for sid,runes in (('3206',(0,1,3)),('3216',(0,1,2,3))):
            for rune in runes:
                row=self.by_key[sid,str(rune)]
                self.assertNotEqual(row[PREFIX+'OnCast'],'0')
                self.assertEqual(row[PREFIX+'OnExCast1'],'0')

    def test_leech_secondary_chain_excludes_main_target(self):
        raw=(self.output/'modifier_tree.mdf').read_bytes()
        for rune in range(4):
            parent=self.by_key['3209',str(rune)]
            node=int(parent[PREFIX+'OnCast'])
            self.assertEqual(struct.unpack_from('<i',raw,12+node*STRIDE+20)[0],5)
            secondary=struct.unpack_from('<i',raw,12+node*STRIDE+16)[0]
            self.assertEqual(struct.unpack_from('<i',raw,12+secondary*STRIDE+20)[0],205)
            child=self.by_key[str(32090+rune),'0']
            scan=int(child[PREFIX+'OnCast'])
            self.assertEqual(struct.unpack_from('<i',raw,12+scan*STRIDE+20)[0],99)
            self.assertEqual(child[PREFIX+'MaxTargetCount'],'2')

    def test_sorcerer_class_alias_is_consistent(self):
        for row in self.rows:
            if row.get('PackageFolder','').startswith('07_Sorcerer'):
                mask=int(row[PREFIX+'Class'])
                if mask&128:self.assertTrue(mask&64,row['Index'])
        for sid in ('3209','3216'):
            for rune in range(4):
                self.assertEqual(self.by_key[sid,str(rune)][PREFIX+'Class'],'192')

    def test_swamp_missile_timer_and_target_damage_chain(self):
        missiles={r['ID']:r for r in read_table(self.output/'missile.txt')[1]}
        raw=(self.output/'modifier_tree.mdf').read_bytes()
        for rune in (0,2,3):
            missile=missiles[str(32110+rune)]
            self.assertEqual(missile['LifeTime'],'6000')
            self.assertEqual(missile['Delay'],'1500')
            self.assertEqual(missile['Interval'],'1000')
            node=int(missile['OnTimeupID'])
            self.assertEqual(struct.unpack_from('<6i',raw,12+node*STRIDE)[::5],(2,2))
            initial=int(missile['OnCreateID'])
            self.assertEqual(struct.unpack_from('<6i',raw,12+initial*STRIDE)[::5],(2,1))
            child=self.by_key[str(32110+rune),'0']
            self.assertNotEqual(child[PREFIX+'OnCast'],'0')
            progress=read_table(self.output/'spell_progress.txt')[1]
            self.assertTrue(any(p['SpellID']==str(32110+rune) and p['Level']=='0' for p in progress))
        before={r['ID']:r for r in read_table(CURRENT/'missile.txt')[1]}
        for sid,row in before.items():
            if sid not in ('32110','32112','32113'):self.assertEqual(row,missiles[sid])

    def test_native_tsv_physical_rows(self):
        for name in ('spell.txt','spell_var.txt','spell_progress.txt'):
            text=(self.output/name).read_text(encoding='utf-16')
            lines=text.splitlines();width=len(lines[0].split('\t'))
            for number,line in enumerate(lines[2:],3):
                self.assertEqual(len(line.split('\t')),width,(name,number))
                if name!='spell.txt':
                    self.assertTrue(line.split('\t')[0].isdigit(),(name,number))

if __name__=='__main__':
    unittest.main()
