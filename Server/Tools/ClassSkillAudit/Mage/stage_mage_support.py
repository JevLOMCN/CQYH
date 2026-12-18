"""Serial mage support candidate: normal-cost Blink and rollback-safe MP boon."""
from pathlib import Path
import csv,hashlib,io,json,sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table

def main():
    source=Path(sys.argv[1]) if len(sys.argv)>1 else HERE/'basic-fireball-candidate'
    out=HERE/'support-candidate';out.mkdir(exist_ok=True)
    tree=Modifiers(source/'modifier_tree.mdf')
    h,rs,enc=read_table(source/'spell.txt');changes=[]
    blink=tree.node(0,268,(2554,1,0),'Mage_Support')
    for row in rs:
        if len(row)<len(h) or row[h.index('SpellCommonAttribute.ID')]!='2554':continue
        assert row[h.index('SpellCommonAttribute.OnExCast1')]=='0','Baseline changed; review needed'
        for key,value in dict(OnExCast1=blink,MaxGrids=5,MaxDistance=640).items():
            i=h.index('SpellCommonAttribute.'+key)
            changes.append(dict(id=2554,rune=row[h.index('SpellCommonAttribute.RuneSlotID')],field=key,old=row[i],new=str(value)))
            row[i]=str(value)
    assert len(changes)==9
    write_table(out/'spell.txt',h,rs,enc)
    aura_source=source/'aura.txt' if (source/'aura.txt').exists() else ROOT/'setting/aura.txt'
    h,rs,enc=read_table(aura_source)
    existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    assert not {'25540','25541'}&existing,'Review existing support aura instead of overwriting'
    client=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/aura.txt')
    keys=crypto.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(client.read_bytes(),keys)
    ws={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for sid in (25540,25541):
        r={key:ws[str(sid)].get(key,'0') or '0' for key in h}
        effect=tree.node(0,1,(17,(1,'X1'),0),'Mage_Support') if sid==25541 else 0
        r.update(TemplateID=str(sid),Group=str(sid),Duration=str(30000 if sid==25540 else 5000),
                 Interval='0',Delay='0',OnAppendID=str(effect),OnRemoveID='0',OnTimeupID='0',
                 SaveToDB='0',RemoveWhenDead='1',CanDispel='1',InitStackCount='1',MaxStackCount='5',
                 StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        rs.append([r[key] for key in h])
    write_table(out/'aura.txt',h,rs,enc);tree.write(out/'modifier_tree.mdf')
    prior=json.loads((source/'manifest.json').read_text(encoding='utf8'))
    manifest=dict(source=str(source),prior_manifest=prior,
                  input_hashes={str(p):hashlib.sha256(p.read_bytes()).hexdigest() for p in [source/'spell.txt',source/'modifier_tree.mdf',aura_source,client]},
                  changes=changes,nodes=tree.added,requires_public_integration=True,ws_verified=False,gui_verified=False,
                  basis='2554true normal200ms blink via native BlinkTo valid landing and5grid cap. Native rank300/250/200/150MP and6/5/4/3s selfCD retained. Prepare mutates only private instance cost before validation, overload30s multiplies2^stack capped5per actualWSMaxStack5 (C#4differs). Only successful relocation adds overload; blocked landing gets no state. Rune1WSsays maxMP, nativeX2=1..4per stack and5s kept, snapshots total delta and native rollback. C#rune1instead magicattack, deliberately follow actualWSdescription and record difference. Rune2applies already-learned2535actual rune graph only when no shield25350..56, no replacement or invented rank. Missing/unlearned shield does not synthesize one; boundary pending. No guessed spell2030..33variants. Normal cooldown/resource/save/relocation/protection still await live evidence.')
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf8');print(out)

if __name__=='__main__':main()
