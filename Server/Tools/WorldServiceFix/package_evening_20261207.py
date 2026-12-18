"""Package the final 20:00+ runtime/console snapshot, no service or remote actions."""
from pathlib import Path
import datetime as dt
import hashlib
import json
import shutil
import zipfile
from stage_boss_lifecycle import decode

REPO=Path(__file__).resolve().parents[3]
WORK=REPO.parents[1]
LIVE=WORK/'releases/ws-release-20261201-v2'
NAME='Final-Evening-20261207'
OUT=WORK/'releases'/NAME

def sha(b):return hashlib.sha256(b).hexdigest()

def main():
    if OUT.exists() or OUT.with_suffix('.zip').exists():
        raise RuntimeError('Release already exists; use a new name rather than replace delivered artifacts')
    fixed={
        'runtime/bin/gameserver/gameserver64.exe':'990689846187503749b05bd845fb92187ec917d63aad09b7e174a1badfba302f',
        'runtime/bin/gateserver/gateserver64.exe':'897796c19267965c8c1c06472881540b8d41e5ecce5646b3a8970a1deacb4053',
        '开区管理控制台/开区管理控制台.exe':'66683fc013b84aaf9197ae82a427d40d8f5fd8e226435578e28403b1d5096ad0',
        'runtime/reference/GlobalMapsInfos.upk':'d23a5606c60cb32ec2c8e8d6e8ab48fc3e87dfcfed9dab114b16c1573ebf062f',
    }
    paths=list(fixed)+[
        'runtime/teleport_link_index.py',
        'runtime/bin/ws-teleport-link-map.txt','runtime/bin/auto-learn-skills.flag',
        'runtime/bin/commonconfig/script/create_role/main.lua',
        'runtime/bin/commonconfig/script/load_role/main.lua',
        'runtime/bin/commonconfig/script/level/main.lua',
        'runtime/bin/commonconfig/script/item/ws_destiny.lua',
        'runtime/bin/commonconfig/script/activity/spawn_npc.lua',
        'runtime/bin/commonconfig/script/activity/main.lua',
        'runtime/bin/commonconfig/script/activity/boss_notices.lua',
        'runtime/bin/commonconfig/setting/shop.txt',
        'runtime/bin/commonconfig/setting/scene.txt',
        'runtime/bin/commonconfig/setting/ws_quest_locations.txt',
        'runtime/bin/commonconfig/setting/spell.txt',
        'runtime/bin/commonconfig/setting/npc.txt',
        'runtime/bin/commonconfig/setting/drop_npc_id.txt',
        'runtime/bin/commonconfig/scene/teleports.bin',
        *[f'runtime/bin/commonconfig/scene/{n}/{n}.scn' for n in ('MirDg12','MirDg12_13','MirDg13_5','MirDg15_7')],
    ]
    assert len(paths)==len(set(paths))==25
    contents={p:(LIVE/p).read_bytes() for p in paths}
    for p,h in fixed.items():assert sha(contents[p])==h,p
    text=contents['runtime/teleport_link_index.py'].decode('utf8')
    assert 'reference/GlobalMapsInfos.upk' in text and 'D:\\WSCY' not in text
    OUT.mkdir(parents=True)
    for p,b in contents.items():
        t=OUT/'01_服务端覆盖'/p;t.parent.mkdir(parents=True,exist_ok=True);t.write_bytes(b)
    doc=REPO/'Documentation/WS_RELEASE_EVENING_20261207.md'
    shutil.copy2(doc,OUT/'00_统一替换说明.md')
    (OUT/'00_先看这里.txt').write_text('本包覆盖2026-12-07晚20:00后的修复。\n先正常停区并退出控制台，再将01_服务端覆盖里面的runtime和开区管理控制台复制到原发布根目录。\n保留账号/IP/端口/数据库/console.json。已有auto-learn-skills.flag时保留你的设置。\n本次玩家客户端无需更新；reference/GlobalMapsInfos.upk仅供服务端校验，不是客户端补丁。\n完整步骤、配套文件、BOSS时间见00_统一替换说明.md。没有安装或增量执行脚本。\n',encoding='utf-8-sig')
    client=OUT/'02_客户端说明';client.mkdir()
    (client/'本次无需更新客户端.txt').write_text('2026-12-07 20:00后无新增玩家客户端文件。\n本次只更新服务端和控制台，不要替换玩家客户端DLL、Config或地图包。\n早晨已单独交付的客户端补丁不重复夹带在本包。\n服务端runtime/reference/GlobalMapsInfos.upk只作来源校验，勿当客户端补丁上传。\n',encoding='utf-8-sig')
    docs=OUT/'03_专题修改记录';docs.mkdir()
    sources={
        '初始技能和命运礼盒.md':'Server/Tools/ClassSkillAudit/STARTER_AUTO_LEARN_20261207.md',
        '地图法阵.md':'Server/Tools/WsTeleportSync/REPAIR_20261207.md',
        '沃玛教主五任务.md':'Server/Tools/ClientServicesRepair/QUEST1645_MEETING_20261207.md',
        '战魂.md':'Server/Tools/SorcererSync/SUMMON.md',
        'BOSS刷新和树妖.md':'Server/Tools/WorldServiceFix/BOSS_LIFECYCLE_20261207.md',
    }
    for name,p in sources.items():shutil.copy2(REPO/p,docs/name)
    extracts=OUT/'04_关键行对照_不要覆盖成整表';extracts.mkdir()
    specs=[('shop.txt','ShopID',{'5000'}),('npc.txt','TemplateID',{'5148'}),
           ('drop_npc_id.txt','NpcTemplateID',{'5148'}),
           ('spell.txt','SpellCommonAttribute.ID',{'32034','32035'})]
    for name,col,ids in specs:
        text,_=decode(contents['runtime/bin/commonconfig/setting/'+name]);ls=text.splitlines();h=ls[0].split('\t')
        if col not in h:
            if name=='shop.txt':col='ShopTemplateID'
            if col not in h:raise ValueError('Missing extract identity '+name)
        i=h.index(col);picked=[l for l in ls[1:] if len(l.split('\t'))==len(h) and l.split('\t')[i] in ids]
        assert picked,name
        (extracts/(name+'.关键行.tsv')).write_text('\r\n'.join([ls[0]]+picked)+'\r\n',encoding='utf-8-sig')
    (extracts/'说明.txt').write_text('这些仅供对照或合并服务器自定义表，绝不是完整数据表。不要拿这些摘录覆盖正式shop/npc/drop/spell.txt。\n正常覆盖文件都在01_服务端覆盖。\n',encoding='utf-8-sig')
    # Refuse a moving snapshot; every payload still equals its live source.
    for p,b in contents.items():assert (LIVE/p).read_bytes()==b,p
    items=[]
    for p in sorted(OUT.rglob('*')):
        if p.is_file():items.append(dict(path=p.relative_to(OUT).as_posix(),bytes=p.stat().st_size,sha256=sha(p.read_bytes())))
    manifest=dict(name=NAME,revision='2-boss-notices',scope_from='2026-12-07T20:00:00+08:00',
        created=dt.datetime.now(dt.timezone(dt.timedelta(hours=8))).isoformat(),
        branch='codex/ws-sync-105',server_console_payload_files=len(paths),player_client_payload_files=0,
        remote_touched=False,gameplay_verified=False,local_ready=True,install_script=False,files=items)
    (OUT/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf8')
    lines=[f"{x['sha256']}  {x['path']}" for x in items]
    lines.append(sha((OUT/'manifest.json').read_bytes())+'  manifest.json')
    (OUT/'SHA256SUMS.txt').write_text('\n'.join(lines)+'\n',encoding='utf8')
    archive=OUT.with_suffix('.zip')
    building=archive.with_suffix('.zip.building')
    with zipfile.ZipFile(building,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
        for p in sorted(OUT.rglob('*')):
            if p.is_file():z.write(p,p.relative_to(OUT).as_posix())
    with zipfile.ZipFile(building) as z:
        assert z.testzip() is None
        for x in items:assert sha(z.read(x['path']))==x['sha256'],x['path']
        assert z.read('manifest.json')==(OUT/'manifest.json').read_bytes()
    building.replace(archive)
    digest=sha(archive.read_bytes());archive.with_suffix('.zip.sha256.txt').write_text(digest+'  '+archive.name+'\n',encoding='ascii')
    evidence=REPO/'Documentation/ReleaseManifests';evidence.mkdir(exist_ok=True)
    (evidence/(NAME+'.files.json')).write_bytes((OUT/'manifest.json').read_bytes())
    delivery=dict(archive=str(archive),bytes=archive.stat().st_size,sha256=digest,
        payload_files=len(paths),player_client_payload_files=0,archive_members=len(items)+2,
        crc_verified=True,all_member_sha_verified=True,remote_touched=False)
    (evidence/(NAME+'.delivery.json')).write_text(json.dumps(delivery,ensure_ascii=False,indent=2),encoding='utf8')
    print(json.dumps(delivery,ensure_ascii=False,indent=2))

if __name__=='__main__':main()
