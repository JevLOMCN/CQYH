"""Decode modifier v4 using the repository's packed modifier_file_def.h."""
from pathlib import Path
import json,struct,sys
from catalog import ROOT,rows
def nodes():
    raw=(ROOT/'setting/modifier_tree.mdf').read_bytes();tag,version,count=struct.unpack_from('<IIi',raw)
    stride=24+128+3*1028;assert tag==0x46434b4d and version==4 and len(raw)==12+count*stride
    result=[]
    for i in range(count):
        at=12+i*stride;kind,parent,yes,no,next,key=struct.unpack_from('<6i',raw,at)
        params=[]
        for j in range(3):
            off=at+152+j*1028;params.append({'x':struct.unpack_from('<i',raw,off)[0],
                'expression':raw[off+4:off+1028].split(b'\0')[0].decode('gbk','replace')})
        result.append({'id':i,'kind':kind,'parent':parent,'yes':yes,'no':no,'next':next,'key':key,
            'name':raw[at+24:at+152].split(b'\0')[0].decode('gbk','replace'),'params':params})
    return result
def reachable(data,root):
    todo=[root];seen=set()
    while todo:
        i=todo.pop()
        if not i or i in seen:continue
        assert 0<i<len(data),(root,i)
        seen.add(i);n=data[i];todo.extend(n[k] for k in ('yes','no','next'))
    return [data[i] for i in sorted(seen)]
def main():
    data=nodes();result=[]
    for row in rows('spell.txt'):
        ident=row.get('SpellCommonAttribute.ID','')
        if not ident.isdigit() or not 2040<=int(ident)<=2059:continue
        entries={}
        for key,value in row.items():
            if key.startswith('SpellCommonAttribute.') and ('On' in key or key.endswith('Node') or 'Effect' in key or 'Roll' in key) and str(value).isdigit() and int(value)>0:
                if key.split('.')[-1] in ('CasterCheckNode','TargetCheckNode','OnLearn','OnForget','OnEquip','OnUnEquip','OnPrepare','OnCast','OnBreak','OnBulletCreate','BeforeRoll','AfterRoll','BeforeEffect','AfterEffect','OnExCast1','OnExCast2','OnExCast3','OnExCast4','OnExCast5'):
                    entries[key.split('.')[-1]]=reachable(data,int(value))
        result.append({'spell':ident,'rune':row['SpellCommonAttribute.RuneSlotID'],'trees':entries})
    Path(sys.argv[1]).write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'skills':len(result),'nodes':len(data),'unique_character_functions':sorted({n['key'] for r in result for t in r['trees'].values() for n in t if n['kind']==0})}))
if __name__=='__main__':main()
