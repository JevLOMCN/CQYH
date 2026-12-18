"""Repair only the invalid IDs introduced by the earlier spawn generator."""
from pathlib import Path
import hashlib,json,struct,sys
from catalog import ROOT
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WorldServiceFix'))
from audit_world_services import scn,table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def sha(data):return hashlib.sha256(data).hexdigest()
def main():
    out=BASE/'archer-spawn-index-candidate';out.mkdir(exist_ok=True);entries=[];changes=[]
    names=('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf')
    for name in names:(out/name).write_bytes((ROOT/'setting'/name).read_bytes())
    for row in table(ROOT/'setting/scene.txt'):
        if not row.get('SceneID','').isdigit():continue
        name=row['ConfigName'];relative=Path('scene')/name/(name+'.scn');source=ROOT/relative
        if not source.exists() or struct.unpack_from('<I',source.read_bytes(),4)[0]!=12:continue
        points=scn(source);single=[p for p in points if p['kind']=='single'];ids=[p['id'] for p in single]
        assert len(ids)==len(set(ids)),('Duplicate scene IDs',relative)
        bad=[p for p in single if p['id']<0 or p['id']>=1024]
        if not bad:continue
        used={p['id'] for p in single if 0<=p['id']<1024};original=source.read_bytes();data=bytearray(original);allowed=set()
        for point in bad:
            assert len(point['templates'])==1 and point['id']==900000+point['templates'][0],('Unrecognized invalid point',relative,point)
            ident=max(used,default=0)+1;assert ident<1024,('No safe appended ID',relative);used.add(ident)
            off=point['record_offset']+4;struct.pack_into('<i',data,off,ident);allowed.update(range(off,off+4))
            changes.append({'map':int(row['SceneID']),'file':relative.as_posix(),'npc':point['templates'][0],'old_id':point['id'],'new_id':ident,'native_position':[point[k] for k in ('x','y','z')]})
        assert len(data)==len(original) and all(i in allowed for i,(a,b) in enumerate(zip(data,original)) if a!=b)
        target=out/relative;target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
        after=scn(target);assert len(after)==len(points)
        assert all({k:v for k,v in a.items() if k!='id'}=={k:v for k,v in b.items() if k!='id'} for a,b in zip(points,after))
        assert all(0<=p['id']<1024 for p in after if p['kind']=='single')
        entries.append({'relative':relative.as_posix(),'before':sha(original),'after':sha(data),'map':int(row['SceneID'])})
    assert len(entries)==11 and len(changes)==17,(len(entries),len(changes))
    manifest={'basis':'Only17 point ID integers change across11 SCNs. All original IDs below1024, NPC templates, coordinates, directions, AI, respawn values and other blocks stay byte-identical. Source generator no longer uses900000+template IDs. Runtime loader and scene writer receive bounds guards in paired binary.',
      'input_hashes':{n:sha((ROOT/'setting'/n).read_bytes()) for n in names},'scene_entries':entries,'point_changes':changes}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'output':str(out),'maps':len(entries),'points':len(changes),'changes':changes}))
if __name__=='__main__':main()
