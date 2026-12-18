"""Connect actual shipped Pursuit1934 to learned Dart1541 and its owned mark."""
from pathlib import Path
import hashlib,json,shutil
from catalog import ROOT
from native_config import Modifiers,read_table,write_table
from stage_rogue_dart import BASE,RECALL_PROFILE
def main():
    setting=ROOT/'setting';out=BASE/'rogue-dart-recall-candidate';out.mkdir(exist_ok=True)
    tree=Modifiers(setting/'modifier_tree.mdf')
    mark=tree.node(0,67,(15412,15412,1),'Rogue_PursuitMark')
    check=tree.node(0,226,(1541,1,0),'Rogue_PursuitRune');tree.link(check,yes=mark)
    h,rs,e=read_table(setting/'spell.txt')
    cast=next(r[h.index('SpellCommonAttribute.OnCast')] for r in rs if len(r)>=len(h) and r[h.index('SpellCommonAttribute.ID')]=='1541')
    changed=[]
    for row in rs:
        if len(row)<len(h):continue
        sid=row[h.index('SpellCommonAttribute.ID')]
        if sid=='1541':values={'NextSpell':'1934'}
        elif sid=='1934':values=dict(RECALL_PROFILE,OnCast=cast,CasterCheckNode=str(check))
        else:continue
        for key,value in values.items():row[h.index('SpellCommonAttribute.'+key)]=value
        changed.append((sid,row[h.index('SpellCommonAttribute.RuneSlotID')],values))
    write_table(out/'spell.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    for name in ('spell_var.txt','aura.txt','missile.txt'):shutil.copy2(setting/name,out/name)
    names=('spell.txt','spell_var.txt','aura.txt','missile.txt','modifier_tree.mdf')
    manifest={'input_hashes':{name:hashlib.sha256((setting/name).read_bytes()).hexdigest() for name in names},'changes':changed,'nodes':tree.added,
        'basis':'Actual shipped WS1934 index1541_CQ_KillerDart.rune1.1934_1 is Pursuit, not an unrelated public skill. ParentNextSpell creates the nonpersistent child; SwitchSpell uses current parent rank/rune. Requires own15412 plus learned Dart rune1; original marked target resolved even when1934 request has no target. Supports both actual1934 and compatibility1541 recast without changing request IDs. Run-slow X4 frame-to-ms conversion happens in a copied Aura parameter block, because typed MDF X selectors ignore expression labels.'}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
