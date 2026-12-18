"""Restore2559 real authored native field entities/damage/secondary effects."""
from pathlib import Path
import csv,hashlib,io,json,sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table

def main():
    source=Path(sys.argv[1]) if len(sys.argv)>1 else HERE/'elements-candidate'
    out=HERE/'starfall-candidate';out.mkdir(exist_ok=True)
    tree=Modifiers(source/'modifier_tree.mdf')
    h,rs,enc=read_table(source/'spell.txt');changes=[]
    cast=tree.node(0,268,(2559,1,0),'Mage_Starfall')
    for row in rs:
        if len(row)<len(h):continue
        sid=row[h.index('SpellCommonAttribute.ID')];values={}
        if sid=='2559':
            assert row[h.index('SpellCommonAttribute.OnExCast1')]=='0'
            values=dict(OnExCast1=cast)
        elif sid in ('25590','25591','25592'):
            assert row[h.index('SpellCommonAttribute.BeforeEffect')]=='0'
            values=dict(BeforeEffect=tree.node(1,1,((1,'X1'),(2,'X2'),0),'Mage_Starfall'),
                        MaxTargetCount=20,ElementaryType={'25590':3,'25591':4,'25592':6}[sid],TrigEvent=0)
        for key,value in values.items():
            i=h.index('SpellCommonAttribute.'+key)
            changes.append(dict(id=sid,rune=row[h.index('SpellCommonAttribute.RuneSlotID')],field=key,old=row[i],new=str(value)))
            row[i]=str(value)
    write_table(out/'spell.txt',h,rs,enc);(out/'spell_var.txt').write_bytes((source/'spell_var.txt').read_bytes())
    missile_source=source/'missile.txt' if (source/'missile.txt').exists() else ROOT/'setting/missile.txt'
    h,rs,enc=read_table(missile_source);pulse=tree.node(2,2,name='Mage_Starfall');missile_changes=[]
    for row in rs:
        if len(row)<len(h) or row[h.index('ID')] not in tuple(map(str,range(25590,25596))):continue
        assert row[h.index('OnTimeupID')]=='0'
        for key,value in dict(OnTimeupID=pulse,OnCreateID=0,OnCollisionID=0).items():
            i=h.index(key);missile_changes.append(dict(id=row[h.index('ID')],field=key,old=row[i],new=str(value)));row[i]=str(value)
    write_table(out/'missile.txt',h,rs,enc)
    h,rs,enc=read_table(source/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    ids=(25590,25593,25594,25595);assert not set(map(str,ids))&existing
    client=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/aura.txt')
    keys=crypto.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(client.read_bytes(),keys)
    ws={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for sid in ids:
        assert str(sid) in ws
        r={key:ws[str(sid)].get(key,'0') or '0' for key in h}
        effect=0
        if sid==25594:effect=tree.chain([tree.node(0,1,(a,(1,'X1'),0),'Mage_Starfall') for a in (18,19)])
        if sid==25595:effect=tree.node(0,1,(22,(1,'X1'),0),'Mage_Starfall')
        r.update(TemplateID=str(sid),Group=str(sid),Category='2',Duration='2000' if sid==25590 else '7000',
                 OnAppendID=str(effect),OnRemoveID='0',OnTimeupID='0',Interval='0',Delay='0',
                 SaveToDB='0',RemoveWhenDead='1',CanDispel='1',InitStackCount='1',MaxStackCount='1',
                 StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        if sid==25593:r.update(Interval='1000',Delay='1000',OnTimeupID=str(tree.node(0,63,name='Mage_Starfall')),
                              EffectValue='0',EffectValueX='1',EffectPct='0',EffectPctX='0',AttackType='2',IgnoreDefense='1')
        rs.append([r[key] for key in h])
    write_table(out/'aura.txt',h,rs,enc);tree.write(out/'modifier_tree.mdf')
    prior=json.loads((source/'manifest.json').read_text(encoding='utf8'))
    manifest=dict(source=str(source),prior_manifest=prior,
                  input_hashes={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in [source/'spell.txt',source/'spell_var.txt',source/'aura.txt',source/'modifier_tree.mdf',missile_source,client]},
                  changes=changes,missile_changes=missile_changes,nodes=tree.added,ws_verified=False,gui_verified=False,
                  basis='2559normalA00reference sequential50%then50%then100%, eachuses50%alternate; exactfire3/8 ice3/8 lightning1/4, notguesseduniform. Rune1/2/3fixedfire/ice/lightning usesactual25593..95missiles; normal25590..92. Native350ms lifetime/300msdelay/200msinterval givesone scheduledpulse, retain(no blankettimingchange). Fieldsown wrapper25590..92copy reallevel/first4params, noABIchange, sixactualresources. NativeX1/X2NPCflat/coef vsX3/X4playerflat/coef retained, runeparentscopiedprivately.20hostiletargetcap perreference. Player2s resist reducesnextstarfall20/30/40/50%perreference; secondary50%chance onlyrealHPdamage. SidecarX5/X6: fireflat22/rune35and7/8s; ice/lightning22/rune35s withauthored1000msmoveslow/-500magdodge, explicitnativeinterpretation differsC#fixed5s20/3frames/-1000. Firetick1s native63actualHPdamage; slow/dodge rollbackdirectsnapshots. No2558credit forbase2559. Runeenhancementlinkto2558unimplementedpending. RealRNG/entity/pulse/damage/probability/playerresist/casterownership/expiry/mapcleanupawaitWS.')
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf8');print(out)

if __name__=='__main__':main()
