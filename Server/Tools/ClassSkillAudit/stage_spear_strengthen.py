"""Learned strengthened Thrust armor break and Hook natural bonus states."""
from pathlib import Path
import csv,hashlib,io,json
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'spear-strengthen-candidate';out.mkdir(exist_ok=True);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Spear_Strengthen')
    h,rs,e=read_table(setting/'spell.txt')
    for row in rs:
        if len(row)<len(h) or row[h.index('SpellCommonAttribute.ID')]!='1204':continue
        assert row[h.index('SpellCommonAttribute.AfterEffect')]=='0'
        row[h.index('SpellCommonAttribute.AfterEffect')]=str(node(1,141,(1304,0,0)))
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    txt,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(txt),delimiter='\t')}
    for sid in (13040,13050,13051):
        assert str(sid) not in existing
        src=client[str(sid)];row={k:src.get(k,'0') or '0' for k in h}
        append=tree.chain([node(0,1,(2,(1,'X1'),0)),node(0,1,(3,(2,'X2'),0))]) if sid==13040 else 0
        row.update(TemplateID=str(sid),Group=str(sid),Category='2' if sid==13040 else '1',Type='0',Duration=src['Duration'],Interval='0',Delay='0',OnAppendID=str(append),OnRemoveID='0',OnTimeupID='0',RemoveWhenDead='1',SaveToDB='0',CanDispel='1' if sid==13040 else '0',InitStackCount='1',MaxStackCount='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='3' if sid==13040 else '1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        rs.append([row[k] for k in h])
    write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('spell.txt','aura.txt','modifier_tree.mdf')},'nodes':tree.added,
      'basis':'1304/1305only actually learned passives; no expandedpassive slots or free unlock. Thrust1204realpositivehit appends actualclient13040three seconds: nativeflatX2thenpercentX1physicaldeflower/upper, snapshotdeltasclamp0androllback, onlyown oldmarker refreshed. StrengthenedHook nativeX3interpreted chance1000/1500/2000; doubleRendoneextra layer hasactualclient13050five-secondICD, cap5andownvariantmigration preserve. Against ownfive-stackRend positiveattack nativeX2interpretedflat20/35/50extra afterdefense, area half, actual13051one-secondICD. Units explicitly reconstructed because C#hasno1304/1305files; chance/amplitude retain nativeparams and clientICDdurations. Bonus remains subjectto native enhancement/resistance and parry; no repeateddirect subtraction/globaltemplate mutation.'}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
