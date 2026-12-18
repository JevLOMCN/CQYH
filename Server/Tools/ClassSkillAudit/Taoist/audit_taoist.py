"""Read actual WS roots, runtime handlers/graphs and reference nodes; no writes outside output."""
from pathlib import Path
import csv, io, json, hashlib, struct, sys
BASE=Path(__file__).resolve().parent
sys.path.insert(0,str(BASE.parent))
from catalog import ROOT,crypto
from native_config import read_table
CLIENT=Path(r'D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/spell.txt')
REF=Path(r'D:/TLCY/天龙传永/游戏数据/Database/System/技能数据/技能数据')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def table(p):
    h,rs,_=read_table(p)
    return [dict(zip(h,r)) for r in rs if len(r)>=len(h)]
def main():
    keys=crypto.load_tables(Path(r'D:/客户端加解密/keys/ws_pos_tables.bin'),None)
    txt,enc,kind=crypto.source_text(CLIENT.read_bytes(),keys)
    client=list(csv.DictReader(io.StringIO(txt),delimiter='\t'))
    spells=table(ROOT/'setting/spell.txt');blob=(ROOT/'setting/modifier_tree.mdf').read_bytes()
    pre='SpellCommonAttribute.'
    roots=[r for r in client if r.get(pre+'ID','').isdigit() and (3000<=int(r[pre+'ID'])<=3108 or r[pre+'ID']=='31040') and int(r.get(pre+'Class') or 0)&16 and r.get(pre+'CanEquip')=='1' and r.get(pre+'RuneSlotID')=='0']
    ids={r[pre+'ID'] for r in roots}
    reference=[]
    for p in REF.rglob('*.txt'):
        try:d=json.loads(p.read_text(encoding='utf-8-sig'))
        except (ValueError,UnicodeError):continue
        if d.get('技能职业')==4 or str(d.get('自身技能编号')) in ids:
            reference.append({'path':str(p),'sha256':sha(p),'data':d})
    def graph(root):
        todo=[root];seen=set();out=[]
        while todo:
            i=todo.pop(0)
            if not i or i in seen:continue
            seen.add(i);off=12+i*3236
            if off+3236>len(blob):out.append({'id':i,'invalid':True});continue
            k,parent,y,n,nxt,fn=struct.unpack_from('<6i',blob,off)
            params=[]
            for j in range(3):
                a=off+152+j*1028
                params.append([struct.unpack_from('<i',blob,a)[0],blob[a+4:a+1028].split(b'\0')[0].decode(errors='replace')])
            out.append({'id':i,'kind':k,'function':fn,'params':params,'yes':y,'no':n,'next':nxt});todo.extend([y,n,nxt])
        return out
    records=[]
    for root in roots:
        sid=root[pre+'ID'];native=[r for r in spells if r.get(pre+'ID')==sid]
        records.append({'id':int(sid),'client':root,'client_variants':[r for r in client if r.get(pre+'ID')==sid],'native':native,'graphs':{r[pre+'RuneSlotID']:{k:graph(int(v)) for k,v in r.items() if (k.startswith(pre+'On') or k==pre+'BeforeEffect') and v.isdigit() and int(v)>0} for r in native},'reference':[r for r in reference if str(r['data'].get('自身技能编号'))==sid]})
    out=BASE/'audit';out.mkdir(exist_ok=True)
    report={'client_sha256':sha(CLIENT),'native_sha256':sha(ROOT/'setting/spell.txt'),'mdf_sha256':sha(ROOT/'setting/modifier_tree.mdf'),'client_encoding':enc,'client_kind':kind,'roots':records,'native_class_rows':[r for r in spells if r.get(pre+'Class')=='16'],'reference':reference,'gui_verified':False,'ws_verified':False}
    (out/'roots.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    lines=['# 道士逐根清单','',f'客户端根技能 {len(records)}；客户端SHA {sha(CLIENT)}。仅审计，不代表验收。','', '| ID | 名称 | WS类型 | 原生类型 | 原生处理器 | Next/强化 |','|---|---|---|---|---|---|']
    for r in records:
        c=r['client'];n=r['native'][0] if r['native'] else {};handlers=', '.join(k[len(pre):]+'='+v for k,v in n.items() if k.startswith(pre+'On') and v.isdigit() and int(v))
        lines.append(f"|{r['id']}|{c.get('ClientCommonAttribute.AbilityName','')}|{c.get(pre+'CastType')}|{n.get(pre+'CastType')}|{handlers or '空（待追踪）'}|{n.get(pre+'NextSpell')}/{n.get(pre+'StrengthenSpellID')}|")
    (BASE/'ROOT_INVENTORY.md').write_text('\n'.join(lines)+'\n',encoding='utf-8')
    print('\n'.join(lines))
if __name__=='__main__':main()
