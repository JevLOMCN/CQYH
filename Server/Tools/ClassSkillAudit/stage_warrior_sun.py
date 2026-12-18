"""Sun Chasing is an area sword hit, not a stale-locked-target single hit."""
from pathlib import Path
import hashlib,json,sys
from catalog import ROOT
from native_config import read_table,write_table
def main():
    timing='--timing' in sys.argv
    setting=ROOT/'setting';out=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')/('warrior-sun-timing-candidate' if timing else 'warrior-sun-candidate');out.mkdir(exist_ok=True)
    h,rs,e=read_table(setting/'spell.txt');changes=[]
    for row in rs:
        if len(row)>=len(h) and row[h.index('SpellCommonAttribute.ID')]=='1434':
            if row[h.index('SpellCommonAttribute.RuneSlotID')]=='1':continue
            assert row[h.index('SpellCommonAttribute.OnExCast1')]==('103' if timing else '6694')
            row[h.index('SpellCommonAttribute.OnExCast1')]='103'
            if timing:
                assert row[h.index('SpellCommonAttribute.ExCastTime1')]=='0'
                row[h.index('SpellCommonAttribute.ExCastTime1')]='250'
            changes.append(row[h.index('SpellCommonAttribute.RuneSlotID')])
    assert len(changes)==3;write_table(out/'spell.txt',h,rs,e)
    (out/'manifest.json').write_text(json.dumps({'input_hashes':{'spell.txt':hashlib.sha256((setting/'spell.txt').read_bytes()).hexdigest()},'changes':changes,'timing_fix':timing,'basis':'Root1038 selects1434 but no95/97. Old6694requires locked-target79thenChar5single damage; replace with native4grid3line/max4area103scan+damage. First area-only candidate still failed: definitive native ResetTimeParam schedules only ExCastTime>0, yet r0/2/3time0. Timing candidate sets250ms (rune1already250kept), preserves preparation/flag14/privatevars/runes/CD/range. Pending real WS;GUI=false.'},indent=2),encoding='utf8');print(out)
if __name__=='__main__':main()
