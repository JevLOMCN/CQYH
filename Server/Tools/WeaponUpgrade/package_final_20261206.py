"""Create a direct-overlay release from verified local files; no deployment."""
from pathlib import Path
import hashlib,json,shutil,zipfile,subprocess,sys,csv,io
R=Path(__file__).resolve().parents[3]
RT=Path('D:/1.05/releases/ws-release-20261201-v2/runtime')
CL=Path('D:/WSCY/CQYH_无双/CQYH_无双')
A=Path('D:/1.05/compat-audit-20261206')
NAME='Final-After-5530527a-20261207-v4'
OUT=Path('D:/1.05/releases')/NAME;ZIP=OUT.with_suffix('.zip')
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def main():
    assert not OUT.exists() and not ZIP.exists(),'Preserve existing release; choose a new name'
    branch=subprocess.check_output(['git','branch','--show-current'],cwd=R,text=True).strip()
    head=subprocess.check_output(['git','rev-parse','HEAD'],cwd=R,text=True).strip()
    assert branch=='codex/ws-sync-105' and head.startswith('5530527a')
    expected={}
    for folder,file in [('weapon-five','deployment.json'),('city-talent','deployment.json'),('bicheng-seven','audit-and-deployment.json')]:
        data=json.loads((A/folder/file).read_text('utf8'))
        for record in data['files']:
            if record.get('label','runtime')!='runtime':continue
            target=Path(record.get('target',RT/record['path'])) if 'path' in record else Path(record['target'])
            expected[target]=record['after']
    ice=json.loads(Path("D:/1.05/compat-audit-20261207/dragon-ice/deployment.json").read_text("utf8"))
    for v in ice["files"]:expected[RT/v["path"]]=v["after"]
    cadence=json.loads(Path("D:/1.05/compat-audit-20261207/physical-cadence/deployment.json").read_text("utf8"))
    for v in cadence["files"]:expected[RT/v["path"]]=v["after"]
    feedback=json.loads(Path("D:/1.05/compat-audit-20261207/user-feedback/deployment.json").read_text("utf8"))
    for v in feedback["files"]:expected[RT/v["path"]]=v["after"]
    for p,digest in expected.items():assert sha(p)==digest,('latest deployed file drift',p)
    mount=json.loads(Path('D:/1.05/releases/Mount-AutoBattle-Riding-20261206/文件校验.json').read_text('utf8'))
    for v in mount['files']:
        if v['kind']=='server-required' and not v['path'].endswith('gameserver64.exe'):
            rel=Path(v['path']).relative_to('服务端/runtime');assert sha(RT/rel)==v['sha256'],rel
    client_manifest=json.loads((R/'Client/Patches/WS-20261206/manifest.json').read_text('utf8'))
    for v in client_manifest['files']:assert sha(CL/v['path'])==v['sha256'],v['path']
    setting=['aura.txt','modifier_tree.mdf','spell.txt','missile.txt','ws_mount_defaults.txt','ws_mount_effects.txt','ws_mount_bleed.txt','ws_auto_battle_targets.txt','ws_auto_loot.txt','npc.txt','scene.txt','mail_template.txt']
    scripts=['item/main.lua','item/ws_destiny.lua','newai/6809/main.lua','newai/6829/main.lua','newai/6839/main.lua','newai/6849/main.lua','newai/6528/main.uh','newai/6192/main.lua','newai/6192/main.uh','newai/6192/ws_exchange.lua','stringtable/stringtable.lh']
    relative=['bin/gameserver/gameserver64.exe','bin/gateserver/gateserver64.exe','bin/manageserver/manageserver64.exe']+['bin/commonconfig/setting/'+v for v in setting]+['bin/commonconfig/script/'+v for v in scripts]
    assert len(relative)==26 and len(set(relative))==26
    sys.path.insert(0,str(R/'Server/Tools/WsSettingsSync'));import ws_settings_sync as codec
    table_counts={}
    for name in ('aura.txt','spell.txt','missile.txt','npc.txt','scene.txt','mail_template.txt'):
        text,_=codec.decode_text((RT/'bin/commonconfig/setting'/name).read_bytes())
        rows=list(csv.reader(io.StringIO(text),delimiter='\t'));bad=[i+1 for i,row in enumerate(rows) if any(row) and len(row)!=len(rows[0])]
        assert not bad,(name,bad[:10]);table_counts[name]={'columns':len(rows[0]),'rows':len(rows)}
    entries=[]
    def add(src,path,kind):
        assert src.is_file(),src
        assert src.suffix.casefold() not in ('.pdb','.sql','.ini','.log','.dmp')
        assert src.name.casefold() not in ('item.txt','shop.txt','launcher.json','console.json','accounts.json','processes.json')
        entries.append((src,path,kind,sha(src)))
    for rel in relative:add(RT/rel,'服务端/runtime/'+rel,'server-required')
    for rel in ('Binaries/Win64/ws_105_visual_patch.dll','MMOGame/Config/spell.txt','MMOGame/Config/missile.txt'):
        add(CL/rel,'客户端/'+rel,'client-previous-mount-batch')
    add(R/'Documentation/WS_RELEASE_AFTER_5530527A_20261207_V4.md','发布说明.md','notes')
    for src in [R/'Server/Tools/WeaponUpgrade/FIVE_ATTRIBUTES_20261206.md',R/'Server/Tools/WeaponUpgrade/BICHENG_SEVEN_20261206.md',R/'Server/Tools/WorldServiceFix/CITY_TALENT_20261206.md',R/'Server/Tools/MountSkillAudit/LOCAL_ACCEPTANCE_20261206.md',R/'Server/Tools/MountSkillAudit/MOUNT_CAST_20261206.md',R/'Server/Tools/MountSkillAudit/DRAGON_ICE_20261207.md',R/'Server/Tools/ClientServicesRepair/PHYSICAL_CADENCE_20261207.md',R/'Server/Tools/ClientServicesRepair/USER_FEEDBACK_20261207.md']:
        add(src,'参考文档/'+src.name,'reference')
    OUT.mkdir();records=[]
    for src,rel,kind,digest in entries:
        dest=OUT/rel;dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(src,dest)
        assert sha(src)==digest==sha(dest),rel
        records.append({'path':rel,'kind':kind,'size':dest.stat().st_size,'sha256':digest})
    meta={'release':NAME,'branch':branch,'base_commit':head,'server_required_files':26,'client_files':3,'client_changes_since_base':False,'client_note':'same previous mount batch; unnecessary to replace again if already installed','no_install_script':True,'remote_deployed':False,'local_restart_for_packaging':False,'gui_verified':False,'new_ws_tests_for_packaging':False,'new_gs_built_for_dragon_ice':True,'dragon_ice_parameter_checks':56,'physical_cadence_checks':1810,'gs_sha256':sha(RT/relative[0]),'gate_sha256':sha(RT/relative[1]),'manage_sha256':sha(RT/'bin/manageserver/manageserver64.exe'),'table_shape_checks':table_counts,'files':records}
    (OUT/'文件校验.json').write_text(json.dumps(meta,ensure_ascii=False,indent=2),encoding='utf8')
    files=sorted(p for p in OUT.rglob('*') if p.is_file());assert len(files)==39
    with zipfile.ZipFile(ZIP,'x',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for p in files:z.write(p,p.relative_to(OUT).as_posix())
    with zipfile.ZipFile(ZIP) as z:
        assert z.testzip() is None
        assert len(z.namelist())==len(files)
        for p in files:assert hashlib.sha256(z.read(p.relative_to(OUT).as_posix())).hexdigest()==sha(p)
    digest=sha(ZIP);ZIP.with_suffix('.zip.sha256.txt').write_text(digest+'  '+ZIP.name+'\n',encoding='ascii')
    evidence=Path('D:/1.05/compat-audit-20261207/final-after-5530527a-v4');evidence.mkdir(exist_ok=True)
    result={'release_dir':str(OUT),'zip':str(ZIP),'zip_sha256':digest,'zip_size':ZIP.stat().st_size,'file_count':len(files),'server_files':26,'client_files':3,'crc_verified':True,'archive_each_file_sha_verified':True,'remote_touched':False,'local_restart':False,'compiled_for_packaging':False}
    (evidence/'ACCEPTANCE.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf8')
    shutil.copy2(OUT/'文件校验.json',evidence/'files.json')
    print(json.dumps(result,ensure_ascii=False,indent=2))
if __name__=='__main__':main()
