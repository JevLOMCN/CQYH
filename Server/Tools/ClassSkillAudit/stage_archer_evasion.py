"""Restore the missing close-range retreat, without replacing legacy graphs."""
from pathlib import Path
import hashlib,json,struct
from catalog import ROOT,crypto
OUT=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129\archer-evasion-candidate')
def main():
    OUT.mkdir(parents=True,exist_ok=True);blob=bytearray((ROOT/'setting/modifier_tree.mdf').read_bytes())
    count=struct.unpack_from('<i',blob,8)[0];assert len(blob)==12+count*3236
    first=count;records=[]
    for offset,(key,yes,next,params) in enumerate([(79,first+1,first+2,(0,0,0)),(5,0,0,(0,0,0)),(106,first+3,0,(512,0,0)),(8,0,0,(-4,100,0))]):
        record=bytearray(3236);parent=first if offset==1 else first+2 if offset==3 else 0
        struct.pack_into('<6i',record,0,0,parent,yes,0,next,key)
        name=('WS105_Archer_Evasion_'+str(first+offset)).encode();record[24:24+len(name)]=name
        for j,value in enumerate(params):
            v=str(value).encode();record[156+j*1028:156+j*1028+len(v)]=v
        blob.extend(record);records.append({'id':first+offset,'key':key,'params':params})
    struct.pack_into('<i',blob,8,count+4)
    text,encoding=crypto.decode_text((ROOT/'setting/spell.txt').read_bytes());lines=text.splitlines(keepends=True)
    headers=lines[0].rstrip('\r\n').split('\t');changes=[]
    for i,line in enumerate(lines[1:],1):
        r=line.rstrip('\r\n').split('\t')
        if len(r)<len(headers) or r[headers.index('SpellCommonAttribute.ID')]!='2056':continue
        col=headers.index('SpellCommonAttribute.OnExCast1');assert r[col]=='101','Review existing event before replacing'
        r[col]=str(first);lines[i]='\t'.join(r)+line[len(line.rstrip('\r\n')):]
        changes.append({'spell':2056,'rune':int(r[headers.index('SpellCommonAttribute.RuneSlotID')]),'event':first})
    assert len(changes)==5
    (OUT/'modifier_tree.mdf').write_bytes(blob);(OUT/'spell.txt').write_bytes(''.join(lines).encode(encoding))
    report={'staged_only':True,'base_node_count':count,'new_nodes':records,'spell_changes':changes,
        'reference':'C#20561..20565: retreat once by4 grids when target is within4 grids; existing native Dash navigation and real movement notices',
        'timing':'100ms native Dash parameter ->1 frame input at16FPS; native stepping produces the actual travel duration',
        'scope':'Restores retreat after real shot; rune secondary effects remain under audit',
        'input_hashes':{name:hashlib.sha256((ROOT/'setting'/name).read_bytes()).hexdigest() for name in ('spell.txt','modifier_tree.mdf')}}
    (OUT/'manifest.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8');print(json.dumps(report,ensure_ascii=True))
if __name__=='__main__':main()
