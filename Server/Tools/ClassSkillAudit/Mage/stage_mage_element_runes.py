"""Append real WS rune aura resources and native effect nodes after void stage."""
from pathlib import Path
import csv,hashlib,io,json,sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
from catalog import crypto
from native_config import Modifiers,read_table,write_table


def main():
    source=Path(sys.argv[1]) if len(sys.argv)>1 else HERE/'void-candidate'
    out=HERE/'element-runes-candidate';out.mkdir(exist_ok=True)
    for n in ('spell.txt','spell_var.txt','missile.txt'):(out/n).write_bytes((source/n).read_bytes())
    tree=Modifiers(source/'modifier_tree.mdf')
    h,rs,enc=read_table(source/'aura.txt')
    existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    ids=tuple(range(25512,25521))+(25521,25525,25533)
    assert not set(map(str,ids))&existing
    client=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/aura.txt')
    keys=crypto.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(client.read_bytes(),keys)
    ws={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for sid in ids:
        assert str(sid) in ws,('Missing WS rune resource',sid)
        r={key:ws[str(sid)].get(key,'0') or '0' for key in h}
        effect=0
        if sid==25525:effect=tree.node(0,1,(9,(1,'X1'),0),'Mage_Element_Runes')
        if sid==25533:effect=tree.chain([tree.node(0,1,(a,(1,'X1'),0),'Mage_Element_Runes') for a in (18,19)])
        r.update(TemplateID=str(sid),Group=str(sid),Category='2' if sid in (25521,25533) else '1',
                 Duration='10000' if sid in (25521,25525) else '1500' if sid==25533 else '20000',
                 Delay='0',Interval='0',OnAppendID=str(effect),OnRemoveID='0',OnTimeupID='0',
                 SaveToDB='0',RemoveWhenDead='1',CanDispel='1',InitStackCount='1',MaxStackCount='1',
                 StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        if sid==25521:r.update(Delay='2000',Interval='2000',OnTimeupID=str(tree.node(0,63,name='Mage_Element_Runes')),
                              EffectValue='0',EffectValueX='1',EffectPct='0',EffectPctX='0',AttackType='2',IgnoreDefense='1')
        rs.append([r[k] for k in h])
    write_table(out/'aura.txt',h,rs,enc);tree.write(out/'modifier_tree.mdf')
    manifest=dict(source=str(source),prior_manifest=json.loads((source/'manifest.json').read_text(encoding='utf8')),
                  nodes=tree.added,new_auras=list(ids),requires_public_integration=True,requires_module='runes-version',
                  client_sha256=hashlib.sha256(client.read_bytes()).hexdigest(),
                  basis='2558r1fireburn25521rank6/9/12/15,WSfirst2s/interval2s/life10s (referencefirst1s differs); native63HPdamage. r2self25525maxmagic+10/10s referenceattr9; nativeChar1directrollback. r3target25533life1.5s; slow188ms3frames reconstructed as reference has no magnitude. Threecastready/fourthconsume, exact realWS25512..20visuals; no invented ability IDs. All effects need WS expiry/damage/ownership acceptance.',
                  ws_verified=False,gui_verified=False)
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf8');print(out)


if __name__=='__main__':main()
