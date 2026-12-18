"""Check changed scalar cells against the actual native READ_* loader contract."""
from pathlib import Path
import argparse,json,re,collections
from audit_settings import decode,table
from stage_settings import serialize,KEYS
from validate_references import load,row_key

def contracts(repo):
    repo=Path(repo);defines={};texts=[]
    for p in (repo/'Server/Common/define').glob('*.h'):
        try:s=decode(p.read_bytes())[0]
        except (ValueError,UnicodeError):continue
        defines.update(re.findall(r'#define\s+(\w+)\s+"([A-Za-z0-9_]+)"',s))
    for folder in ['Server/Common/fusion/src/data','Server/NewServer/src/gameworld/scene','Server/NewServer/src/gameworld/spell']:
        for p in (repo/folder).glob('*.cpp'):
            try:texts.append(decode(p.read_bytes())[0])
            except (ValueError,UnicodeError):pass
    world=decode((repo/'Server/NewServer/src/gameworld/scene/game_world.cpp').read_bytes())[0]
    bindings={t:defines[c]+'.txt' for t,c in re.findall(r'CDataManager\s*<\s*(\w+)\s*>\s*::GetInstance\(\)\.Init\(\s*(\w+)',world) if c in defines}
    result={}
    for text in texts:
        for m in re.finditer(r'BOOL\s+(\w+)::ReadLine\s*\(',text):
            t=m[1];name=bindings.get(t)
            if not name:continue
            end=text.find('\nBOOL ',m.end());body=text[m.start():end if end>=0 else len(text)]
            result.setdefault(name,{}).update({field:kind for kind,field in re.findall(r'READ_(INT|TIME|FLOAT|INT64|UINT64)\s*\(\s*"([^"]+)"',body)})
    return result
def validate(repo,baseline,candidate,out,prune=False):
    out=Path(out);out.mkdir(parents=True,exist_ok=True);rules=contracts(repo);old=load(baseline);current=load(candidate);bad=[];reverted=[]
    for name,cols in rules.items():
        if name not in current or name not in old:continue
        t=current[name];b=old[name];by=collections.defaultdict(list)
        for row in b['rows']:by[row_key(name,b,row)].append(row)
        rows=[]
        for row in t['rows']:
            key=row_key(name,t,row);original=by.get(key,[]);issues=[]
            for field,kind in cols.items():
                if field not in t['headers']:continue
                ix=t['headers'].index(field);v=row[ix]
                if not v or (original and all(r[ix]==v for r in original)):continue
                pattern=r'[-+]?(?:\d+(?:\.\d*)?|\.\d+)' if kind=='FLOAT' else r'[-+]?\d+'
                if not re.fullmatch(pattern,v.strip()):issues.append({'field':field,'kind':kind,'value':v,'reason':'New value is not a native scalar'})
                elif kind!='FLOAT':
                    n=int(v);low=0 if kind=='UINT64' else -(1<<63) if kind=='INT64' else -(1<<31);high=(1<<64)-1 if kind=='UINT64' else (1<<63)-1 if kind=='INT64' else (1<<31)-1
                    if not low<=n<=high:issues.append({'field':field,'kind':kind,'value':v,'reason':'Integer exceeds loader destination range'})
            if issues:
                bad.append({'table':name,'key':key,'issues':issues})
                if prune:
                    rows.extend(original);reverted.append({'table':name,'key':key,'newRowRemoved':not bool(original)});continue
            rows.append(row)
        if prune and rows!=t['rows']:t['rows']=rows;t['path'].write_bytes(serialize(t))
    result={'loaderTablesCovered':len(rules),'nativeContracts':rules,'incompatibleRows':bad,'reverted':reverted,'deployed':False}
    (out/'scalars.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8');print(json.dumps({'loaderTablesCovered':len(rules),'incompatibleRows':len(bad),'reverted':len(reverted)}));return result
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--repo',required=True);p.add_argument('--baseline',required=True);p.add_argument('--candidate',required=True);p.add_argument('--output',required=True);p.add_argument('--prune',action='store_true');a=p.parse_args();validate(a.repo,a.baseline,a.candidate,a.output,a.prune)
