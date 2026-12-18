"""Data-only2738 passive using existing registration/roll/aura contracts.

Does not modify the frozen mage module or PUBLIC_INTEGRATION.patch.
"""
from pathlib import Path
import csv,hashlib,io,json,sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table

def main():
    source=Path(sys.argv[1]) if len(sys.argv)>1 else HERE/'starfall-candidate'
    out=HERE/'void-candidate';out.mkdir(exist_ok=True)
    tree=Modifiers(source/'modifier_tree.mdf')
    h,rs,enc=read_table(source/'spell.txt');changes=[]
    append=tree.node(0,69,(27380,0,(2,'X2')),'Mage_Void')
    chance=tree.node(0,158,(0,(1,'X1'),10000),'Mage_Void');tree.link(chance,yes=append)
    # Native instant object children also emit accepted-cast14. Filter actual
    # requestable Mage roots before rolling, otherwise fireball rolls twice.
    ids=sorted({int(r[h.index('SpellCommonAttribute.ID')]) for r in rs if len(r)>=len(h)
                and r[h.index('PackageFolder')]=='02_Mage'
                and r[h.index('SpellCommonAttribute.CanEquip')]=='1'
                and r[h.index('SpellCommonAttribute.ID')].isdigit()
                and r[h.index('SpellCommonAttribute.CastType')] in ('1','3','4')})
    gate=0
    for sid in reversed(ids):
        check=tree.node(0,83,(sid,-1,0),'Mage_Void');tree.link(check,yes=chance,no=gate);gate=check
    # meoOnCharCastSuccess=14, native Char17 owns registration and rollback.
    equip=tree.node(0,17,(14,gate,0),'Mage_Void')
    for row in rs:
        if len(row)<len(h) or row[h.index('SpellCommonAttribute.ID')]!='2738':continue
        i=h.index('SpellCommonAttribute.OnEquip');assert row[i]=='0'
        changes.append(dict(id=2738,field='OnEquip',old=0,new=equip));row[i]=str(equip)
    assert len(changes)==1
    write_table(out/'spell.txt',h,rs,enc)
    for name in ('spell_var.txt','missile.txt'):(out/name).write_bytes((source/name).read_bytes())
    h,rs,enc=read_table(source/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    assert '27380' not in existing
    client=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/aura.txt')
    keys=crypto.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(client.read_bytes(),keys)
    ws=next(r for r in csv.DictReader(io.StringIO(text),delimiter='\t') if r.get('TemplateID')=='27380')
    r={key:ws.get(key,'0') or '0' for key in h}
    effect=tree.chain([tree.node(0,1,(21,(4,'X4'),0),'Mage_Void'),
                       tree.node(0,1,(22,(3,'X3'),0),'Mage_Void'),
                       tree.node(0,1,(18,-63,0),'Mage_Void'),tree.node(0,1,(19,-63,0),'Mage_Void')])
    r.update(TemplateID='27380',Group='27380',Category='1',Duration='10000',Interval='0',Delay='0',
             OnAppendID=str(effect),OnRemoveID='0',OnTimeupID='0',SaveToDB='0',RemoveWhenDead='1',CanDispel='1',
             InitStackCount='1',MaxStackCount='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',
             StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
    rs.append([r[key] for key in h]);write_table(out/'aura.txt',h,rs,enc);tree.write(out/'modifier_tree.mdf')
    prior=json.loads((source/'manifest.json').read_text(encoding='utf8'))
    manifest=dict(source=str(source),prior_manifest=prior,
                  input_hashes={n:hashlib.sha256((source/n).read_bytes()).hexdigest() for n in ('spell.txt','spell_var.txt','aura.txt','missile.txt','modifier_tree.mdf')},
                  changes=changes,nodes=tree.added,eligible_roots=ids,ws_verified=False,gui_verified=False,data_only_after_module_freeze=True,
                  basis='2738actualWSvoidblessing27380. NativeChar17OnEquipregisterscharacteraccepted-castevent14andundoesonunequip, Char158rollX1=10/10/15/20%, Char69captureall4passiveparamsanddurationX2=5/5/7/10s. AgilitynativeX4=1/1/1/2andmagicdodgeX3=300/300/600/1000directrollback. Movementamountnotshipped: explicitlyreconstructoneframefasterwalk/run(-63ms)allranks, noinventedspeedformulaornegatedXtag. No guessed30sCDfrom27381resourcealone. Registrationonlyacceptedcastsnotresourcefail; explicitrealMagerootwhitelistChar83excludesplayeroriginhiddenchildrenwhichalsoemit14, sofireballdoesnotdouble-roll; commongenericnonMageskillsnotyetmapped; eventoccursaftervalidation/cooldownwritebeforetheordinaryMPdeduct. Passiveequip/unequip/probability/naturalrollback/controlboundariesneedWS. Existingfrozenmoduleandpublicpatchunchanged.')
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf8');print(out)

if __name__=='__main__':main()
