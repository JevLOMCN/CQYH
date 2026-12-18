"""Seven disposable classes: level gates, zero practice and saved skill ranks."""
from pathlib import Path
import argparse,csv,json,secrets,struct,sys
sys.path.insert(0,r'D:\1.05\server-runtime-ws')
from probe_ws_functional_chain import Client
from probe_ws_basics import gm

def rows(name):
    b=(Path(r'D:\1.05\server-runtime-ws\bin\commonconfig\setting')/name).read_bytes()
    return list(csv.DictReader(b.decode('utf-16' if b[:2]==b'\xff\xfe' else 'utf-8-sig').splitlines(),delimiter='\t'))

class Tracked(Client):
    def __init__(self,job):
        self.book={};super().__init__('lv',class_id=job)
    def track(self,k,p):
        super().track(k,p)
        if k==18:
            self.book={struct.unpack_from('<H',p,a)[0]:{'level':p[a+5],'pts':struct.unpack_from('<H',p,a+2)[0]}
                for a in range(12,len(p),6)}
        elif k==89 and struct.unpack_from('<I',p,2)[0]==self.role:
            self.book[struct.unpack_from('<H',p,6)[0]]={'level':p[8],'pts':0}
        elif k==90:self.book.pop(struct.unpack_from('<H',p,2)[0],None)
        elif k==125:self.book.setdefault(struct.unpack_from('<H',p,2)[0],{'pts':0})['level']=p[4]
        elif k==126:self.book.setdefault(struct.unpack_from('<H',p,2)[0],{'level':0})['pts']=struct.unpack_from('<H',p,4)[0]

def main():
    parser=argparse.ArgumentParser();parser.add_argument('output',type=Path)
    parser.add_argument('--class-id',type=int,choices=range(7));args=parser.parse_args()
    output=args.output;result={'success':False,'gui_observed':False,'classes':[]}
    original=secrets.token_hex
    secrets.token_hex=lambda n:('%06d'%secrets.randbelow(1000000)) if n==3 else original(n)
    spells={int(r['SpellCommonAttribute.ID']):r for r in rows('spell.txt')
        if r.get('SpellCommonAttribute.ID','').isdigit() and r.get('SpellCommonAttribute.RuneSlotID')=='0'
        and r.get('SpellCommonAttribute.CanEquip')=='1' and (r.get('ClientCommonAttribute.ShowUIWhenUnlearn')=='1'
        or r['SpellCommonAttribute.ID'] in ('2531','3002','3200'))}
    progress={(int(r['SpellID']),int(r['Level'])):int(r['RequireLevel']) for r in rows('spell_progress.txt')
        if r.get('SpellID','').isdigit() and r.get('Level','').isdigit()}
    available={(int(r['ID']),int(r['Level'])) for r in rows('spell_var.txt')
        if r.get('ID','').isdigit() and r.get('Level','').isdigit() and r.get('RuneSlotID')=='0'}
    spells={id:r for id,r in spells.items() if (id,0) in available}
    c=None
    try:
        for job in (range(7) if args.class_id is None else (args.class_id,)):
            c=Tracked(job);report={'class':job,'role':c.role,'stages':[]};result['classes'].append(report)
            mask=128 if job==6 else 64 if job==5 else 1<<job
            own={id:r for id,r in spells.items() if (job==1 if id==2531 else job==4 if id==3002
                else job==6 if int(r['SpellCommonAttribute.Class'])&128 else bool(int(r['SpellCommonAttribute.Class'])&mask))}
            for level in (6,7,11,16,60):
                gm(c,f'level {level}');c.drain(.3)
                expected={}
                for id,r in own.items():
                    required=int(r['SpellCommonAttribute.RequireLevel']) or progress.get((id,0),0)
                    if level<required:continue
                    rank=0
                    while rank<3 and (id,rank) in progress and level>=progress[id,rank] and (id,rank+1) in available:rank+=1
                    expected[id]=rank
                for id,rank in expected.items():
                    assert id in c.book,f'class{job} level{level}: missing{id}'
                    assert c.book[id]['level']==rank,f'class{job} level{level} skill{id}: {c.book[id]} expected rank{rank}'
                    assert c.book[id]['pts']==0,f'class{job} skill{id} still requires practice'
                foreign=set(c.book)&(set(spells)-set(own))
                assert not foreign,f'class{job}: learned foreign class roots{foreign}'
                report['stages'].append({'level':level,'verified_roots':len(expected),'ranks':expected})
            if job==6:
                assert 3218 not in c.book,'Unowned book replacement was gifted automatically'
                # 3217 is explicitly granted by the existing create-role script.
                if 3217 in c.book:gm(c,'forgetspell 3217')
                gm(c,'learnspell 3217 0')
                assert c.book[3217]['level']==0
                c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,20);assert c.wait(1004);c.enter()
                rank=0
                while rank<3 and (3217,rank) in progress and 60>=progress[3217,rank] and (3217,rank+1) in available:rank+=1
                assert c.book[3217]['level']==rank and c.book[3217]['pts']==0,'Owned primer did not advance automatically'
                report['owned_primer_3217_rank']=rank
            before={id:value.copy() for id,value in c.book.items() if id in own or (job==6 and id==3217)}
            c.game.send(struct.pack('<HI',10,c.role));assert c.wait(1009,20);assert c.wait(1004);c.enter()
            assert all(c.book.get(id)==value for id,value in before.items()),'Skill rank or points changed after save/reentry'
            report['saved_reentry']=True;report['errors']=c.errors
            assert not c.errors
            c.close();c=None
        result['success']=True
    except BaseException as error:
        result['error']=str(error);raise
    finally:
        if c:c.close()
        secrets.token_hex=original
        output.write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
        print(json.dumps({'success':result['success'],'classes_completed':len(result['classes']),'error':result.get('error')},ensure_ascii=False))
if __name__=='__main__':main()
