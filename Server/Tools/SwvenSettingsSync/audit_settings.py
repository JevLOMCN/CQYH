"""Inventory every new-client resource and native setting; never mutate either input."""
from __future__ import annotations
import argparse,hashlib,json,collections,re,csv,io
from pathlib import Path

SCOPES={'Client','Server','Both','N/A','None'}
def sha(b): return hashlib.sha256(b).hexdigest().upper()
def decode(raw):
    if raw.startswith((b'\xff\xfe',b'\xfe\xff')): return raw.decode('utf-16'),'utf-16'
    if raw[:200].count(b'\x00')>len(raw[:200])//5 and len(raw)%2==0:return raw.decode('utf-16-le'),'utf-16-le'
    for enc in ['utf-8-sig','gb18030']:
        try:
            s=raw.decode(enc)
            if '\x00' not in s:return s,enc
        except UnicodeError:pass
    raise ValueError('Unknown text encoding')
def table(path,client=False):
    raw=path.read_bytes();text,enc=decode(raw);lines=text.splitlines()
    if not lines or '\t' not in lines[0]:raise ValueError('Not a TSV table')
    # Client export is CSV-escaped TSV; native CTabFile is literal TSV.
    # Feeding native literal leading quotes to csv.reader can swallow later rows.
    parsed=list(csv.reader(io.StringIO(text),delimiter='\t')) if client else [line.split('\t') for line in lines]
    header=parsed[0];header[0]=header[0].lstrip('\ufeff');rows=[];bad=[];preamble=[]
    for n,line in enumerate(lines[1:],2):
        if not line.strip():continue
        r=line.split('\t')
        if len(r)!=len(header):bad.append({'line':n,'columns':len(r),'expected':len(header)})
        r=(r+['']*len(header))[:len(header)]
        if sum(v in SCOPES for v in r)>=max(2,len(header)//2):preamble.append(r);continue
    for r in parsed[1:]:
        if not r or not any(r):continue
        r=(r+['']*len(header))[:len(header)]
        if sum(v in SCOPES for v in r)>=max(2,len(header)//2):continue
        rows.append(r)
    return {'headers':header,'rows':rows,'preamble':preamble,'encoding':enc,'badRows':bad,'sha256':sha(raw)}

def audit(client,server,out):
    client=Path(client);server=Path(server);out=Path(out);out.mkdir(parents=True,exist_ok=True)
    maps={'client':{},'server':{}};entries=[]
    for side,root in [('client',client),('server',server)]:
        for p in sorted(root.rglob('*')):
            if not p.is_file():continue
            rec={'side':side,'file':p.relative_to(root).as_posix(),'bytes':p.stat().st_size}
            try:
                t=table(p,client=side=='client');maps[side][p.name.lower()]=(p,t)
                rec.update({'kind':'table','columns':len(t['headers']),'rows':len(t['rows']),'preambleRows':len(t['preamble']),'keyColumn':t['headers'][0],'badRowCount':len(t['badRows']),'sha256':t['sha256']})
            except (ValueError,UnicodeError) as e:rec.update({'kind':'non_table','reason':str(e),'sha256':sha(p.read_bytes())})
            entries.append(rec)
    comparisons=[]
    for name in sorted(set(maps['client'])|set(maps['server'])):
        s=maps['client'].get(name);t=maps['server'].get(name)
        r={'file':name,'status':'shared' if s and t else 'client_only' if s else 'server_only'}
        if s and t:
            sh=s[1]['headers'];th=t[1]['headers'];common=[x for x in th if x in sh]
            r.update({'clientColumns':len(sh),'serverColumns':len(th),'clientRows':len(s[1]['rows']),'serverRows':len(t[1]['rows']),'sharedColumns':common,'clientOnlyColumns':[h for h in sh if h not in th],'serverOnlyColumns':[h for h in th if h not in sh]})
            key=next((k for k in ['Index','QuestTempID','SceneID','AttributeID','TemplateID','ID','GroupID'] if k in sh and k in th),None)
            if key:
                sc=collections.Counter(row[sh.index(key)] for row in s[1]['rows']);tc=collections.Counter(row[th.index(key)] for row in t[1]['rows'])
                r.update({'candidateKey':key,'clientNewKeys':len(sc.keys()-tc.keys()),'serverOnlyKeys':len(tc.keys()-sc.keys()),'clientDuplicateKeys':len([v for v in sc.values() if v>1]),'serverDuplicateKeys':len([v for v in tc.values() if v>1])})
        comparisons.append(r)
    report={'client':str(client),'server':str(server),'allFiles':entries,'tables':comparisons,'counts':dict(collections.Counter(r['status'] for r in comparisons)),'deployed':False}
    (out/'inventory.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'files':len(entries),'tables':report['counts'],'shared':[{'name':r['file'],'rows':f"{r['clientRows']}/{r['serverRows']}",'cols':f"{r['clientColumns']}/{r['serverColumns']}"} for r in comparisons if r['status']=='shared']},ensure_ascii=False))
    return report
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--client',required=True);p.add_argument('--server',required=True);p.add_argument('--output',required=True);a=p.parse_args();audit(a.client,a.server,a.output)
