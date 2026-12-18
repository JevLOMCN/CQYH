"""Validate a staged candidate against its exact source snapshot."""
from pathlib import Path
import argparse,struct
from rebuild_chains import read_table,STRIDE,PREFIX

def validate(current, candidate):
    current,candidate=Path(current),Path(candidate)
    _,before,_=read_table(current/'spell_var.txt')
    _,after,_=read_table(candidate/'spell_var.txt')
    assert len(before)==len(after)
    changes=[]
    for a,b in zip(before,after):
        if a==b:continue
        assert a['ID']=='3213' and a['RuneSlotID']=='3'
        diff={k:(a.get(k),b.get(k)) for k in set(a)|set(b) if a.get(k)!=b.get(k)}
        assert diff=={'Variable5':('X2','X5')},diff
        assert b['Value5'] in ('-810','-1110','-1310','-1610')
        changes.append(b['Level'])
    assert not changes or sorted(changes)==['0','1','2','3']
    for r in after:
        if r.get('ID')=='3213' and r.get('RuneSlotID')=='3':
            assert r['Variable5']=='X5'
    raw=(candidate/'modifier_tree.mdf').read_bytes()
    count=struct.unpack_from('<i',raw,8)[0];assert len(raw)==12+count*STRIDE
    nodes={}
    for i in range(count):
        block=raw[12+i*STRIDE:12+(i+1)*STRIDE]
        name=block[24:152].split(b'\0')[0].decode(errors='replace')
        nodes[name]=(i,block)
    _,auras,_=read_table(candidate/'aura.txt')
    aura=next(a for a in auras if a.get('TemplateID')=='32135')
    assert int(aura['OnAppendID'])==nodes['WS105_Sorc3213_MaxHp'][0]
    # Spell/aura values still carry independent HPX3 and magic-hitX4.
    assert aura['EffectValueX']=='3' and aura['EffectPctX']=='4'
    return True

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--current',required=True);p.add_argument('--candidate',required=True)
    a=p.parse_args();assert validate(a.current,a.candidate);print('PASS: unsafe speed alias removed; HP/magic-hit parameters preserved')
