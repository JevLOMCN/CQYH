"""Stage/apply verified Mage rows while retaining every unrelated source row.

The shared MDF may only gain the verified runtime suffix, never replace an
existing source node. Missing templates referenced by that suffix are appended
as dependencies; existing non-Mage configuration remains byte-for-byte intact.
"""
from pathlib import Path
import argparse,hashlib,json,os,struct,sys,tempfile
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parent))
from catalog import crypto,ROOT
from native_config import read_table

def sha(raw):return hashlib.sha256(raw).hexdigest()

def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);p.add_argument('--apply',action='store_true');a=p.parse_args()
    repo=HERE.parents[3];source=repo/'Server/NewServer/bin/commonconfig/setting';runtime=ROOT/'setting'
    out=a.output.resolve();assert out.is_relative_to(Path(r'D:\1.05\compat-audit-20261127'));out.mkdir(parents=True,exist_ok=True)
    overlay=out/'candidate';overlay.mkdir(exist_ok=True);backup=out/'source-backup';backup.mkdir(exist_ok=True)
    sb=(source/'modifier_tree.mdf').read_bytes();rb=(runtime/'modifier_tree.mdf').read_bytes()
    sc=struct.unpack_from('<i',sb,8)[0];rc=struct.unpack_from('<i',rb,8)[0]
    assert sc<=rc and sb[12:]==rb[12:len(sb)],'Source MDF has independent edits; cannot replace it'
    needs={'spell.txt':set(),'aura.txt':set(),'missile.txt':set()}
    for i in range(sc,rc):
        at=12+i*3236;kind,_,_,_,_,fn=struct.unpack_from('<6i',rb,at)
        def val(j):
            offset=at+152+j*1028
            if struct.unpack_from('<i',rb,offset)[0]:return None
            s=rb[offset+4:offset+1028].split(b'\0')[0].decode('ascii','replace')
            return s if s.isdigit() and int(s)>0 else None
        target='aura.txt' if (kind==0 and fn in (9,69)) or (kind==1 and fn in (4,6)) or (kind==2 and fn in (17,23)) else 'missile.txt' if kind==0 and fn in (7,65) else 'spell.txt' if (kind==0 and fn==205) or (kind==1 and fn in (12,37,38,39)) or (kind==2 and fn==1) else None
        if target and val(0):needs[target].add(val(0))
        if kind==1 and fn==140:
            needs['spell.txt'].update(v for j in range(3) if (v:=val(j)))
    audit=json.loads((HERE.parent/'Mage/audit.json').read_text(encoding='utf8'))
    roots={int(r['id']) for r in audit['records'] if r['root']}
    def family(ident):
        n=int(ident);return n in roots or n//10 in roots or n//100 in roots
    def load(path):
        raw=path.read_bytes();text,enc=crypto.decode_text(raw);assert text.encode(enc)==raw,'Non-lossless source codec'
        lines=text.splitlines(keepends=True);h=lines[0].rstrip('\r\n').split('\t')
        return raw,enc,lines,h
    specs={'spell.txt':('SpellCommonAttribute.ID','SpellCommonAttribute.RuneSlotID'),
           'spell_var.txt':('ID','RuneSlotID','Level'),'aura.txt':('TemplateID',),'missile.txt':('ID',),
           'npc.txt':('TemplateID',),'new_ai.txt':('AIID',),'rune.txt':('RuneID',)}
    manifest=dict(scope='Mage rows plus append-only dependencies of the accepted shared MDF suffix',mdf_original_nodes=sc,mdf_runtime_nodes=rc,tables={},input_hashes={})
    staged={'modifier_tree.mdf':rb};original={'modifier_tree.mdf':sb}
    for name,keys in specs.items():
        raw,enc,lines,h=load(source/name);_,_,rlines,rh=load(runtime/name);assert h==rh,(name,'header drift')
        def parse(line):return dict(zip(h,line.rstrip('\r\n').split('\t')))
        def key(row):
            values=tuple(row.get(k,'') for k in keys)
            return values if all(v.isdigit() for v in values) else None
        index={}
        for i,line in enumerate(lines[1:],1):
            k=key(parse(line))
            if k:index.setdefault(k,[]).append(i)
        changes=[];added=[];changed_indexes=set();result=list(lines)
        for line in rlines[1:]:
            row=parse(line);k=key(row)
            if not k:continue
            ident=k[0]
            mage=family(ident) if name in ('spell.txt','spell_var.txt','aura.txt','missile.txt') else ident in ('1091','1191','1192') if name=='npc.txt' else ident in ('9911','9912') if name=='new_ai.txt' else False
            if name=='spell.txt':mage=mage or 'Mage' in row.get('PackageFolder','')
            if name in ('aura.txt','missile.txt'):mage=mage or 'Mage' in row.get('Index','')
            append_needed=mage or ident in needs.get(name,set()) or (name=='spell_var.txt' and ident in needs['spell.txt'])
            # Rune issuance weights in existing source rows are deliberately
            # untouched; only the15 missing authoritative identities are added.
            if name=='rune.txt':append_needed=ident in {'25353','25503','25392','25402','25541','25542','25571','25572','25573','25581','25582','25583','25591','25592','25593'}
            if k in index:
                if not mage:continue
                assert len(index[k])==1,(name,k,'ambiguous source row')
                i=index[k][0];old=parse(lines[i])
                if old==row:continue
                ending='\r\n' if lines[i].endswith('\r\n') else '\n' if lines[i].endswith('\n') else ''
                result[i]='\t'.join(row.get(col,'') for col in h)+ending;changed_indexes.add(i)
                changes.append(dict(key=k,fields=[col for col in h if old.get(col)!=row.get(col)]))
            elif append_needed:
                added.append(k);result.append('\t'.join(row.get(col,'') for col in h)+'\r\n');index[k]=[len(result)-1]
        assert all(result[i]==line for i,line in enumerate(lines) if i not in changed_indexes),'Unrelated source line changed'
        staged[name]=''.join(result).encode(enc);original[name]=raw
        manifest['tables'][name]=dict(updated=changes,appended=added,unrelated_source_lines_preserved=True)
    for name,data in staged.items():
        manifest['input_hashes'][name]=sha(original[name]);(overlay/name).write_bytes(data)
        saved=backup/name
        if saved.exists():assert saved.read_bytes()==original[name],'Backup belongs to another source revision'
        else:saved.write_bytes(original[name])
    (overlay/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf8')
    import validate_candidate
    validate_candidate.ROOT=source.parent;sys.argv=[sys.argv[0],str(overlay)]
    assert validate_candidate.main()==0,'Source overlay validation failed; nothing applied'
    for name,data in original.items():assert (source/name).read_bytes()==data,'Source changed during staging'
    if a.apply:
        for name,data in staged.items():
            if data==original[name]:continue
            destination=source/name
            with tempfile.NamedTemporaryFile(dir=source,prefix='mage-sync-',suffix='.tmp',delete=False) as f:f.write(data);tmp=Path(f.name)
            os.replace(tmp,destination)
        manifest['applied']=True
    else:manifest['applied']=False
    manifest['output_hashes']={name:sha(data) for name,data in staged.items()}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps(dict(applied=manifest['applied'],tables={k:dict(updated=len(v['updated']),appended=len(v['appended'])) for k,v in manifest['tables'].items()})))
if __name__=='__main__':main()
