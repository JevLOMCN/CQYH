"""2557 per-root active semantics and real rollback-safe attribute snapshots.

Magic accuracy has no verified native attribute/ratio and remains unimplemented.
This candidate deliberately records that limitation instead of assigning accuracy20.
"""
from pathlib import Path
import csv,hashlib,io,json,sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table

def main():
    source=Path(sys.argv[1]) if len(sys.argv)>1 else HERE/'support-candidate'
    out=HERE/'arcana-candidate';out.mkdir(exist_ok=True)
    tree=Modifiers(source/'modifier_tree.mdf')
    h,rs,enc=read_table(source/'spell.txt');changes=[]
    cast=tree.node(0,268,(2557,1,0),'Mage_Arcana')
    for row in rs:
        if len(row)<len(h) or row[h.index('SpellCommonAttribute.ID')]!='2557':continue
        assert row[h.index('SpellCommonAttribute.CastType')]=='0'
        for key,value in dict(CastType=1,LockType=0,TargetObjectType=1,TargetRelationship=1,
                              OnExCast1=cast,ExCastTime1=250,HardTime=725,HardTimeAffectedByCharLevel=0).items():
            i=h.index('SpellCommonAttribute.'+key)
            changes.append(dict(id=2557,rune=row[h.index('SpellCommonAttribute.RuneSlotID')],field=key,old=row[i],new=str(value)))
            row[i]=str(value)
    assert len(changes)==32
    write_table(out/'spell.txt',h,rs,enc)
    var_source=source/'spell_var.txt' if (source/'spell_var.txt').exists() else ROOT/'setting/spell_var.txt'
    h,rs,enc=read_table(var_source);cost_changes=[]
    for row in rs:
        if len(row)<len(h) or row[h.index('ID')]!='2557':continue
        rank=int(row[h.index('Level')]);assert 0<=rank<=3
        slot=next((i for i in range(1,13) if row[h.index('Variable'+str(i))]=='satInitialCostValue'),None)
        if slot is None:slot=next(i for i in range(1,13) if not row[h.index('Variable'+str(i))])
        row[h.index('Variable'+str(slot))]='satInitialCostValue'
        row[h.index('Value'+str(slot))]=str([4,8,11,15][rank])
        cost_changes.append(dict(rune=row[h.index('RuneSlotID')],rank=rank,cost=[4,8,11,15][rank]))
    write_table(out/'spell_var.txt',h,rs,enc)
    h,rs,enc=read_table(source/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    assert not {str(i) for i in range(25571,25575)}&existing
    client=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/aura.txt')
    keys=crypto.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(client.read_bytes(),keys)
    ws={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for sid in range(25571,25575):
        r={key:ws[str(sid)].get(key,'0') or '0' for key in h}
        effect=tree.chain([tree.node(0,1,(9,(1,'X1'),0),'Mage_Arcana'),
                           tree.node(0,1,(16,(2,'X2'),0),'Mage_Arcana')])
        r.update(TemplateID=str(sid),Group='2557',Category='1',Duration='30000',Interval='0',Delay='0',
                 OnAppendID=str(effect),OnRemoveID='0',OnTimeupID='0',SaveToDB='0',RemoveWhenDead='1',
                 CanDispel='1',InitStackCount='1',MaxStackCount='1',
                 StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        rs.append([r[key] for key in h])
    write_table(out/'aura.txt',h,rs,enc);tree.write(out/'modifier_tree.mdf')
    prior=json.loads((source/'manifest.json').read_text(encoding='utf8'))
    manifest=dict(source=str(source),prior_manifest=prior,
                  input_hashes={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in [source/'spell.txt',source/'aura.txt',source/'modifier_tree.mdf',var_source,client]},
                  changes=changes,cost_changes=cost_changes,nodes=tree.added,requires_public_integration=True,
                  ws_verified=False,gui_verified=False,fully_restored=False,
                  basis='2557only WS5->nativeactive1, C#all4variantsB01/A01prove active. Restore C#normalMP4/8/11/15 at native ranks0..3, retain original180s self/groupCD.250ms effect new reconstructedpoint within725ms lifecycle, nativeX3interpreted24/26/28/30s duration (rune3=36/39/42/45s), explicitly pendingtime verification. Actual WS25571..74indices; native rollback directX1maxmagic+X2maxHPsnapshot. C#maxmagic9+2rank orrune1=16+2rank; actualWSsays currentMPtoHP, snapshot10/12/14/16%or blood16/18/20/22% of post-costcurrentMP. Does not reduceMaxMP; nativeMpToHp223hasdifferentcontract. No fake magicaccuracy20: magicaccuracymechanism/ratio still unresolved, so not fullrestoration. C#MaxMPbasis/duration30/40differs explicitly; nativeX3durationis reconstruction. No sharedtemplate/ExtraParamABI changes.')
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf8');print(out)

if __name__=='__main__':main()
