"""Give the cast-phase arrow its real target; preserve normal damage/costs."""
from pathlib import Path
import hashlib,json
from catalog import ROOT
from native_config import read_table,write_table

def main():
    source=ROOT/'setting'
    out=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129\archer-basic-projectile-candidate')
    out.mkdir(exist_ok=True)
    h,rows,enc=read_table(source/'spell.txt');changes=[]
    for r in rows:
        if len(r)<len(h) or r[h.index('SpellCommonAttribute.ID')] not in ('2041','2059'):continue
        get=lambda name:r[h.index('SpellCommonAttribute.'+name)]
        assert get('OnCast') in ('','0') and get('OnExCast1')=='101'
        edits={'OnCast':'101','OnExCast1':'0','ExCastTime1':'0'}
        changes.append({'id':get('ID'),'rune':get('RuneSlotID'),'before':{k:get(k) for k in edits},'after':edits})
        for k,v in edits.items():r[h.index('SpellCommonAttribute.'+k)]=v
    assert len(changes)==4
    write_table(out/'spell.txt',h,rows,enc)
    (out/'manifest.json').write_text(json.dumps({'input_hashes':{'spell.txt':hashlib.sha256((source/'spell.txt').read_bytes()).hexdigest()},'changes':changes,'basis':'The client cast hit-point creates an untargeted simulated projectile when WS96 has zero targets. Previous repair created the real bullet only at ExCast phase0, while native Cast clears its list and OnCast was empty. Restore the existing locked-target79->CreateBullet5 chain101 to OnCast, remove the duplicated phase0 damage. Keep speed, preparation, costs, damage modifiers and other skills unchanged. GUI pending.'},ensure_ascii=False,indent=2),encoding='utf8')
    print(out)
if __name__=='__main__':main()
