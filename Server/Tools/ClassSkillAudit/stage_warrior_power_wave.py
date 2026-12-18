"""Recover the blank Beast Slaughter passive/counter/body from native data."""
from pathlib import Path
import hashlib,json
from catalog import ROOT
from native_config import Modifiers,read_table,write_table
def main():
    setting=ROOT/'setting';out=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129\warrior-power-wave-candidate');out.mkdir(exist_ok=True)
    tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Warrior_Beast_Slaughter')
    check=node(0,85,('b(otNpc)',-1,0))
    wide=tree.chain([node(0,23,('satRangeType','sprtGridMultiLine',0)),node(0,23,('satRangeParam1',5,0)),node(0,23,('satRangeParam2',3,0)),node(0,23,('satMaxTargetCount',5,0)),node(0,93)])
    tree.link(check,yes=wide)
    counter=node(0,168,((3,'X3'),0,0));tree.link(counter,yes=tree.chain([node(0,27,(10320,0,0)),node(0,138,(1,0,0))]),next=check)
    damage=node(1,22,('b(otNpc)',-1,0));tree.link(damage,yes=node(1,1,((2,'X2'),(4,'X4'),0)),no=node(1,1,((1,'X1'),(4,'X4'),0)))
    h,rs,e=read_table(setting/'spell.txt');changed=[]
    for row in rs:
        if len(row)<len(h) or row[h.index('SpellCommonAttribute.RuneSlotID')]!='5':continue
        sid=row[h.index('SpellCommonAttribute.ID')];values={}
        if sid=='1032':
            assert row[h.index('SpellCommonAttribute.OnEquip')]=='0';values={'OnEquip':6020}
        elif sid=='1430':
            assert row[h.index('SpellCommonAttribute.OnPrepare')]=='0'
            values={'OnPrepare':counter,'CasterCheckNode':6980,'OnExCast1':103,'BeforeEffect':damage,'ExCastTime1':100}
        for key,value in values.items():row[h.index('SpellCommonAttribute.'+key)]=str(value)
        if values:changed.append(sid)
    assert len(changed)==2;write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'spell_var.txt');data=[dict(zip(h,r)) for r in rs if len(r)>=len(h)]
    def value(sid,level,name):
        row=next(r for r in data if r.get('ID')==sid and r.get('Level')==level and r.get('RuneSlotID')=='0')
        return next(row['Value'+str(i)] for i in range(1,13) if row.get('Variable'+str(i))==name)
    for row in rs:
        if len(row)<len(h):continue
        d=dict(zip(h,row))
        if d.get('ID')!='1430' or d.get('RuneSlotID')!='5':continue
        for key,val in (('X1',value('14308',d['Level'],'X1')),('X2',value('14309',d['Level'],'X3')),('X4',value('14309',d['Level'],'X4'))):
            assert not any(row[h.index('Variable'+str(i))]==key for i in range(1,13))
            i=next(i for i in range(1,13) if not row[h.index('Variable'+str(i))]);row[h.index('Variable'+str(i))]=key;row[h.index('Value'+str(i))]=val
    write_table(out/'spell_var.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    (out/'manifest.json').write_text(json.dumps({'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('spell.txt','spell_var.txt','modifier_tree.mdf')},'nodes':tree.added,'basis':'1032r5OnEquip0 drops accuracy/counter;1430r5all handlers0. Restore same6020counter registration/currentX3 and private prepare counter/flag1. Only an NPC locked target expands native14309five-grid3line/max5pattern; player retains one-target. Damage uses existing14308playerX1flat and14309NPCX3flat/X4coef, no invented balance, no forcedproc orCDbypass. Root1430damage retained to preserve enhanced1132interaction. C#r5targetsallwhileWSdescriptionlimitsNPC, followWS/native split. Pending real WS/GUI=false.'},indent=2),encoding='utf8');print(out)
if __name__=='__main__':main()
