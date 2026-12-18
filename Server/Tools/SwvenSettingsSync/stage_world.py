"""Stage validated new-client collision/navigation, retaining native spawn blocks."""
from pathlib import Path
import argparse,json,struct,shutil,sys,collections
from audit_settings import table,sha
from stage_portals import Terrain
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WorldServiceFix'))
from audit_world_services import scn

def build(resources,common,candidate,output):
    resources=Path(resources);common=Path(common);candidate=Path(candidate);output=Path(output);output.mkdir(parents=True,exist_ok=True)
    if (candidate/'scene').exists():raise ValueError('Scene candidate already exists; preserve prior evidence')
    shutil.copytree(common/'scene',candidate/'scene')
    files=[];source=resources/'native-world/scene'
    native_names=collections.defaultdict(list)
    for p in (common/'scene').rglob('*'):
        if p.is_file():native_names[p.name.casefold()].append(p)
    for p in sorted(source.rglob('*')):
        if not p.is_file():continue
        rel=p.relative_to(source);raw=p.read_bytes();dest=candidate/'scene'/rel
        native=common/'scene'/rel;alias=None
        if not native.exists() and len(native_names[p.name.casefold()])==1:
            # Match an exact, unique map filename (not nearby coordinates or a similar name).
            native=native_names[p.name.casefold()][0];resolved=native.relative_to(common/'scene')
            alias={'source':rel.as_posix(),'native':resolved.as_posix(),'reason':'exact unique native map filename'}
            dest=candidate/'scene'/resolved
        old=native.read_bytes() if native.exists() else None
        rec={'file':rel.as_posix(),'sourceSha256':sha(raw),'nativeSha256':sha(old) if old is not None else None,'bytes':len(raw)};files.append(rec)
        if alias:rec['pathAlias']=alias
        if p.suffix.lower()=='.scn':
            rec['policy']='native_spawn_and_server_points_retained';continue
        if p.suffix.lower()=='.phx':
            if len(raw)<20 or struct.unpack_from('<II',raw)!=(0x70687978,10):
                rec.update(policy='blocked_unsupported_phx',version=struct.unpack_from('<I',raw,4)[0] if len(raw)>=8 else None);continue
            Terrain(p) # complete version/bounds/zone validation before candidate write
        elif p.suffix.lower()=='.nav':
            if len(raw)<16 or struct.unpack_from('<II',raw)!=(0x6e617669,4):rec['policy']='blocked_unsupported_navigation';continue
        else:rec['policy']='source_auxiliary_not_native_loader_input';continue
        if old is None:rec['policy']='blocked_no_native_scene_identity';continue
        rec['policy']='unchanged' if old==raw else 'client_geometry_staged'
        if old!=raw:dest.write_bytes(raw)
    nt=table(common/'setting/npc.txt');native_npcs={int(r[nt['headers'].index('TemplateID')]) for r in nt['rows'] if r[nt['headers'].index('TemplateID')].isdigit()}
    ct=table(resources/'config/npc.txt',True);client_npcs={int(r[ct['headers'].index('TemplateID')]) for r in ct['rows'] if r[ct['headers'].index('TemplateID')].isdigit()}
    st=table(candidate/'setting/scene.txt');maps=[];missing=[];unsupported=[]
    for row in st['rows']:
        r=dict(zip(st['headers'],row))
        if not r.get('SceneID','').isdigit() or not r.get('ConfigName') or r['ConfigName']=='0':continue
        name=r['ConfigName'];file=candidate/'scene'/name/(name+'.scn')
        if not file.exists():maps.append({'scene':r['SceneID'],'map':name,'status':'native_scn_missing'});continue
        version=struct.unpack_from('<I',file.read_bytes(),4)[0]
        if version!=12:unsupported.append({'scene':r['SceneID'],'map':name,'version':version});continue
        points=scn(file);ids={t for point in points for t in point['templates']}
        outside=sorted(ids-client_npcs);missing.extend({'scene':int(r['SceneID']),'map':name,'template':v,'nativeExists':v in native_npcs} for v in outside)
        maps.append({'scene':int(r['SceneID']),'map':name,'spawnPoints':len(points),'groupPoints':sum(p['kind']=='group' for p in points),'nativeOnlyTemplates':outside,'nativeSpawnSha256':sha(file.read_bytes())})
    report={'files':files,'maps':maps,'nativeOnlySpawnTemplates':missing,'unsupportedNativeScn':unsupported,'counts':dict(collections.Counter(r['policy'] for r in files)),'deployed':False,'runtimeVerified':False}
    (output/'world.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({'world':report['counts'],'mapsAudited':len(maps),'nativeOnlySpawnTemplates':len(missing),'unsupportedNativeScn':len(unsupported)},ensure_ascii=False))
    return report
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--resources',required=True);p.add_argument('--commonconfig',required=True);p.add_argument('--candidate',required=True);p.add_argument('--output',required=True);a=p.parse_args();build(a.resources,a.commonconfig,a.candidate,a.output)
