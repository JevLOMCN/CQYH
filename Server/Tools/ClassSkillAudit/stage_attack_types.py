"""Restore verified WS Stab/Archery types only within the reviewed professions."""
from pathlib import Path
import csv,hashlib,io,json,shutil,struct
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')

def main():
    source=BASE/'rogue-core-candidate';out=BASE/'rogue-attack-types-candidate';out.mkdir(exist_ok=True)
    keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\spell.txt').read_bytes(),keys)
    client={(r['SpellCommonAttribute.ID'],r['SpellCommonAttribute.RuneSlotID']):r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    h,rs,e=read_table(source/'spell.txt');changed=[]
    for row in rs:
        if len(row)<len(h):continue
        ident=row[h.index('SpellCommonAttribute.ID')];rune=row[h.index('SpellCommonAttribute.RuneSlotID')]
        profession=row[h.index('SpellCommonAttribute.Class')];ref=client.get((ident,rune),{})
        target=ref.get('SpellCommonAttribute.AttackType')
        if profession not in ('4','8') or target not in ('4','5'):continue
        col=h.index('SpellCommonAttribute.AttackType')
        if row[col]==target:continue
        changed.append({'spell':ident,'rune':rune,'class_mask':profession,'before':row[col],'after':target});row[col]=target
    assert changed
    write_table(out/'spell.txt',h,rs,e)
    tree=Modifiers(source/'modifier_tree.mdf');edits=[]
    for i in range(tree.count):
        off=12+i*3236;name=tree.blob[off+24:off+152].split(b'\0')[0]
        if name.startswith((b'Archer_WindMinAttack_',b'Archer_WindMaxAttack_')):
            old=tree.blob[off+156:off+1180].split(b'\0')[0];assert old in (b'6',b'7')
            target=b'14' if old==b'6' else b'15'
            tree.blob[off+156:off+1180]=target+bytes(1024-len(target))
            edits.append({'node':i,'before_attribute':int(old),'after_attribute':int(target)})
    assert len(edits)==2
    tree.original=bytes(tree.blob);tree.write(out/'modifier_tree.mdf')
    for name in ('spell_var.txt','aura.txt','missile.txt'):shutil.copy2(source/name,out/name)
    manifest=json.loads((source/'manifest.json').read_text(encoding='utf-8'))
    manifest.update(attack_type_changes=changed,authored_attribute_edits=edits,
        attack_type_basis='Actual WS spell rows declare Stab4/Archery5, with native attribute tables12/13 and14/15. Several legacy native copies incorrectly used physical1, so class gear/inscription changes did not feed damage. Only reviewed Rogue/Archer class masks4/8 are restored from matching WS ID/rune rows; passive placeholder types stay unchanged. Wind Inscription changes actual archery14/15, not physical6/7. Shared bullet correction array indexing4/5 is fixed in C++ without changing valid legacy values.')
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'candidate':str(out),'attack_rows':len(changed),'authored_nodes':edits}))
if __name__=='__main__':main()
