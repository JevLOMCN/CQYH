"""2558 base passive ordinary three-layer state/next-cast coefficient candidate.

Rune1/2/3 extra burning/control/boost and field parent snapshots remain pending.
"""
from pathlib import Path
import csv,hashlib,io,json,sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
from catalog import ROOT,crypto
from native_config import read_table,write_table

def main():
    source=Path(sys.argv[1]) if len(sys.argv)>1 else HERE/'arcana-candidate'
    out=HERE/'elements-candidate';out.mkdir(exist_ok=True)
    # Use serial source, never copy the other profession's complete MDF.
    for name in ('spell.txt','spell_var.txt','modifier_tree.mdf'):
        (out/name).write_bytes((source/name).read_bytes())
    h,rs,enc=read_table(source/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    ids=(25580,25581,25582,25583,25584,25585,25586,25587,25588,25589,25510,25511)
    assert not set(map(str,ids))&existing
    client=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/aura.txt')
    keys=crypto.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(client.read_bytes(),keys)
    ws={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for sid in ids:
        assert str(sid) in ws,('Actual WS resource missing',sid)
        r={key:ws[str(sid)].get(key,'0') or '0' for key in h}
        r.update(TemplateID=str(sid),Group=str(sid),Category='1',Duration='20000',Delay='0',Interval='0',
                 OnAppendID='0',OnRemoveID='0',OnTimeupID='0',SaveToDB='0',RemoveWhenDead='1',
                 RemoveWhenChangeWeapon='1',CanDispel='1',InitStackCount='1',
                 MaxStackCount='3' if sid in (25580,25581,25582) else '1',
                 StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3')
        rs.append([r[key] for key in h])
    write_table(out/'aura.txt',h,rs,enc)
    prior=json.loads((source/'manifest.json').read_text(encoding='utf8'))
    manifest=dict(source=str(source),prior_manifest=prior,input_hashes={n:hashlib.sha256((source/n).read_bytes()).hexdigest()
                   for n in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf')},
                   nodes=[],new_auras=list(ids),requires_public_integration=True,ws_verified=False,gui_verified=False,fully_restored=False,
                   basis='2558base rune0only. ActualWS/C#fire25580and25583..85/ice25582and25586..88/lightning25581and25589/25510/25511. Successful DoEffect before real OnCast credits onlyauthoritativeelementalrootwhitelist once, afterresourcechecks. Thirdcastreadies; fourthsameelementconsumes once andsnapshotnativeX1=1.1/1.4/1.7/2.0 (C#1.2/1.3/1.4/1.5differs). Same cast serial sharesprivatebonus across allnormaldirecttargets/childbullets; no pertarget consuming. Changingelementclears oldcounters/visuals perreference linkedclearbuffs;20s expiry noDBsaving. Ratecache hasnoobjectpointers and20sboundedprune, noExtraParamABIchange. Exclude missile-origin bullets toavoid associating oldfield child with caster newer serial; persistentfield boost unresolved. Rune1/2/3 burning/boost/slow not silently treatedasbase. New rate snapshot and classpassiveequipguard require livephase/rank/area/expiry/multiowner evidence.')
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf8');print(out)

if __name__=='__main__':main()
