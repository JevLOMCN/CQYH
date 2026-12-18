"""Restore the native learned-parent/ready-aura Rogue combo chain."""
from pathlib import Path
import csv,hashlib,io,json,shutil
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')

def main():
    out=BASE/'rogue-combo-candidate';out.mkdir(exist_ok=True)
    setting=ROOT/'setting';tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,params=(0,0,0),yes=0,no=0):
        n=tree.node(kind,key,params,'Rogue_Combo');tree.link(n,yes=yes,no=no);return n
    sh,sr,se=read_table(setting/'spell.txt');changes=[]
    auto=node(0,142,(2,1531,0),no=node(0,192,(2,0,0)))
    listener=node(0,17,(10,node(1,141),0))
    damage=node(1,1,(0,(2,'X2'),0))
    cold=node(0,69,(15380,0,(4,'X4')))
    cold_cast=tree.chain([cold,node(0,69,(15383,0,(4,'X4'))),node(0,268)])
    for row in sr:
        if len(row)<len(sh) or not row[sh.index('SpellCommonAttribute.ID')].isdigit():continue
        sid=int(row[sh.index('SpellCommonAttribute.ID')]);rune=int(row[sh.index('SpellCommonAttribute.RuneSlotID')]);values={}
        if sid==1531:values={'NextSpell':'1930','OnLearn':str(auto),'OnEquip':str(listener)}
        elif sid==1535:values={'NextSpell':'1931'}
        elif sid==1539:values={'NextSpell':'1932'}
        elif sid==1538:values={'OnCast':str(cold_cast)}
        elif sid in (1930,1931,1932):
            ready={1930:15310,1931:15350,1932:15390}[sid]
            cast=node(0,60,(ready,0,0))
            if sid==1932:cast=tree.chain([cast,node(0,60,(15380,0,0)),node(0,60,(15383,0,0))])
            values={'CasterCheckNode':str(node(0,67,(ready,ready,1))),'OnCast':str(cast),'BeforeEffect':str(damage),
                'OnExCast1':'101' if sid==1930 else '103','RangeType':'0' if sid==1930 else '13',
                'RangeParam1':'1' if sid!=1932 else '2','RangeParam2':'0' if sid==1930 else '3',
                'MaxTargetCount':'1' if sid==1930 else '8'}
        if values:
            for key,value in values.items():row[sh.index('SpellCommonAttribute.'+key)]=value
            changes.append({'id':sid,'rune':rune,'fields':values})
    ah,ar,ae=read_table(setting/'aura.txt');existing={r[ah.index('TemplateID')] for r in ar if len(r)>=len(ah)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for sid in (15310,15350,15390,15380,15383):
        assert str(sid) not in existing
        row={k:'0' for k in ah};row.update({k:v for k,v in client[str(sid)].items() if k in row and v!=''})
        row.update(TemplateID=str(sid),Group=str(sid),Category='1',Type='0',TimeCover='0',Duration='15000' if sid in (15310,15350,15390) else '9000',
            StackResetTime='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',
            InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',CanDispel='1',Interval='0',OnAppendID='0',OnRemoveID='0',OnTimeupID='0')
        ar.append([row[k] for k in ah])
    vh,vr,ve=read_table(setting/'spell_var.txt')
    for row in vr:
        if len(row)<len(vh) or row[vh.index('ID')]!='1538' or not row[vh.index('Level')].isdigit():continue
        values=[('X4',9000+3000*int(row[vh.index('Level')]))]
        if row[vh.index('RuneSlotID')]=='1':
            cd=next(row[vh.index('Value'+str(i))] for i in range(1,13) if row[vh.index('Variable'+str(i))]=='X1')
            values.append(('satSelfCoolDown',cd))
        for key,value in values:
            assert key not in row
            i=next(i for i in range(1,13) if not row[vh.index('Variable'+str(i))])
            row[vh.index('Variable'+str(i))]=key;row[vh.index('Value'+str(i))]=str(value)
    write_table(out/'spell.txt',sh,sr,se);write_table(out/'aura.txt',ah,ar,ae);write_table(out/'spell_var.txt',vh,vr,ve);tree.write(out/'modifier_tree.mdf')
    shutil.copy2(setting/'missile.txt',out/'missile.txt')
    manifest={'input_hashes':{name:hashlib.sha256((setting/name).read_bytes()).hexdigest() for name in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf','missile.txt')},
        'changes':changes,'nodes':tree.added,'basis':'Existing native NextSpell learns nonpersistent hidden children1930/1931/1932. Existing SwitchSpell selects actual learned parent rank/rune on every cast. Caster requires and consumes the matching ready aura; no unlearned skill grant or server-side request-ID substitution. Listener uses actual parent X1 chance/X2 damage coefficient. Flame rune4 guaranteed as client description and reference. Coldblood readies all learned stages, retained until FireScythe cast or expiry.',
        'reconstruction':'Reference ready states last15s; Coldblood9s+3s per native rank. Forward multi-line shapes approximate C# directional cell lists with the native scanner.',
        'remaining':'Extra inscription damage/afterimages/DoT/refresh, Coldblood dash/cripple/speed and other Rogue skill families remain in subsequent stages.'}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
