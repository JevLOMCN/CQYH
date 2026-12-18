"""Preserve native base summon graph; reject its existing two-core cap before costs."""
from pathlib import Path
import argparse,hashlib,json,sys
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from native_config import Modifiers,read_table,write_table
def main():
    p=argparse.ArgumentParser();p.add_argument('--setting',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(exist_ok=True)
    tree=Modifiers(a.setting/'modifier_tree.mdf');h,rs,e=read_table(a.setting/'spell.txt');pre='SpellCommonAttribute.';changes=[]
    for r in rs:
        if len(r)<len(h):continue
        sid=r[h.index(pre+'ID')];rune=r[h.index(pre+'RuneSlotID')]
        if sid not in ('3003','3008') or rune!='0':continue
        idx=h.index(pre+'CasterCheckNode');assert r[idx]=='0',('Existing precheck',sid,r[idx])
        r[idx]=str(tree.node(0,190,(2,35 if sid=='3003' else 45,0),'Taoist_NativeCap'))
        changes.append({'id':sid,'rune':rune,'CasterCheckNode':r[idx]})
    assert len(changes)==2
    write_table(a.output/'spell.txt',h,rs,e);tree.write(a.output/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256((a.setting/n).read_bytes()).hexdigest() for n in ('spell.txt','modifier_tree.mdf')},'changes':changes,'nodes':tree.added,'basis':'Only base3003/3008: existing native Char190 two-core cap moved additionally to normal caster validation before MP/material debit. Original spawn graphs/rune semantics/timing/other fields retained. Native check excludes Moon via existing Taoist hook. No minimum level rewrite: native190 does not consume parameter2. Other runes untouched pending independent semantics review.','gui_verified':False,'ws_verified':False}
    (a.output/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
if __name__=='__main__':main()
