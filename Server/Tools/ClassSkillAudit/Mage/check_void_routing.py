"""Symbolically route actual2738MDF to prove one roll/root and no child roll.

Not a server RNG, damage or live WS acceptance test.
"""
from pathlib import Path
import json,struct,sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
from native_config import read_table

def main():
    folder=HERE/'void-candidate';blob=(folder/'modifier_tree.mdf').read_bytes()
    h,rs,_=read_table(folder/'spell.txt')
    row=next(r for r in rs if len(r)>=len(h) and r[h.index('SpellCommonAttribute.ID')]=='2738')
    equip=int(row[h.index('SpellCommonAttribute.OnEquip')])
    def node(i):
        off=12+i*3236;header=struct.unpack_from('<6i',blob,off);params=[]
        for j in range(3):
            pos=off+152+j*1028;kind=struct.unpack_from('<i',blob,pos)[0]
            value=blob[pos+4:pos+1028].split(b'\0')[0].decode('ascii')
            params.append((kind,value))
        return header,params
    n,p=node(equip);assert n[0]==0 and n[5]==17 and p[0]==(0,'14')
    root=int(p[1][1])
    def route(sid,rune,rank):
        current=root;seen=set();trace=[]
        while current:
            assert current not in seen,'MDF cycle';seen.add(current)
            n,p=node(current);assert n[0]==0;trace.append(current)
            if n[5]==83:
                assert all(t==0 for t,_ in p)
                yes=int(p[0][1])==sid and int(p[1][1])&(1<<rune) and (int(p[2][1])==0 or int(p[2][1])==rank)
                current=n[2] if yes else n[3]
            elif n[5]==158:
                assert p==[(0,'0'),(1,'X1'),(0,'10000')]
                child,params=node(n[2]);assert child[5]==69 and params[0]==(0,'27380') and params[2]==(2,'X2')
                return dict(rolls=1,trace=trace)
            else:raise AssertionError(('Unexpected routing function',n[5]))
        return dict(rolls=0,trace=trace)
    manifest=json.loads((folder/'manifest.json').read_text(encoding='utf8'))
    results=[]
    for sid in manifest['eligible_roots']:
        for rank in range(4):
            for rune in range(7):
                r=route(sid,rune,rank);assert r['rolls']==1
                results.append(dict(skill=sid,rank=rank,rune=rune,rolls=1))
    excluded=(25310,25311,25312,25313,25600,25601,25340,25360,25590,25591,25592,2741,2738,9999)
    for sid in excluded:
        r=route(sid,0,0);assert r['rolls']==0
        results.append(dict(skill=sid,rank=0,rune=0,rolls=0,trace=r['trace']))
    report=dict(success=True,kind='isolated MDF routing only',cases=len(results),results=results,
                ws_verified=False,probability_quantified=False,gui_verified=False)
    (folder/'routing-validation.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    print(json.dumps({k:v for k,v in report.items() if k!='results'}))

if __name__=='__main__':main()
