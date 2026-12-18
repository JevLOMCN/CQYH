"""Stage Cold's owned dash/cripple and bounded short-speed state."""
from pathlib import Path
import csv,hashlib,io,json,shutil
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'rogue-cold-candidate';out.mkdir(exist_ok=True);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,params=(0,0,0),yes=0,no=0):
        n=tree.node(kind,key,params,'Rogue_Cold');tree.link(n,yes=yes,no=no);return n
    # Rollback modifiers cannot sit under conditional branches. Persist a
    # copied X2: rune3=-188ms, pending-cripple rune2=0, same rollback snapshot.
    speed=tree.chain([node(0,1,(18,(2,'X2'),0)),node(0,1,(19,(2,'X2'),0))])
    h,rs,e=read_table(setting/'spell.txt');changes=[]
    for row in rs:
        if len(row)<len(h):continue
        sid=row[h.index('SpellCommonAttribute.ID')];rune=row[h.index('SpellCommonAttribute.RuneSlotID')]
        if sid=='1538':
            visual=15384 if rune=='1' else 15385 if rune=='2' else 15383
            root=tree.chain([*[node(0,60,(aid,0,0)) for aid in (15381,15382,15383,15384,15385)],node(0,69,(15380,0,(4,'X4'))),node(0,69,(visual,0,(4,'X4'))),node(0,268),node(0,268,(1538,0,0))])
            values={'OnCast':str(root)}
        elif sid=='1930':values={'OnCast':str(tree.chain([node(0,268,(1538,1,0)),node(0,60,(15310,0,0))]))}
        elif sid=='1932':values={'OnCast':str(tree.chain([node(0,60,(aid,0,0)) for aid in (15390,15380,15382,15383,15384,15385)]))}
        else:continue
        for key,value in values.items():row[h.index('SpellCommonAttribute.'+key)]=value
        changes.append((sid,rune,values))
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for sid in (15381,15382,15384,15385,15386):
        assert str(sid) not in existing
        row={k:'0' for k in h};row.update({k:v for k,v in client[str(sid)].items() if k in row and v!=''})
        row.update(TemplateID=str(sid),Group=str(sid),Category='1',Type='0',Duration='2000' if sid==15386 else '15000',
            StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',InitStackCount='1',MaxStackCount='1',StackResetTime='1',
            RemoveWhenDead='1',SaveToDB='0',CanDispel='1',OnAppendID=str(speed) if sid==15381 else '0',OnRemoveID='0',OnTimeupID='0',Interval='0')
        rs.append([row[k] for k in h])
    write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    for name in ('spell_var.txt','missile.txt'):shutil.copy2(setting/name,out/name)
    names=('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf','missile.txt')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in names},'changes':changes,'nodes':tree.added,
        'basis':'C# Cold-triggered1930 max3grids and15382ready; native Dash checks every grid and sends49, no teleport across blockers. Current private1930 range extended only with own15380+15382. Rune2 pending15381 consumed only on actual1930 hit, target15331 guaranteed for nativeColdX1duration. Distinct shipped15383/84/85visuals,15386dashafterimage. All source target checks/busy/cooldown/PK remain.',
        'reconstruction':'Actual WS rune3 has no speed magnitude parameters or reference template. Reuse shipped15381 residual-step state with conditional rune3 speed-3frames (188ms), initial3sec; positive player damage extends1sec to maximum3sec remaining, cannot resurrect expired state. Rune2 uses same state only as pending marker with no speed modifier. Explicit reconstruction, not official recovered balance.'}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
