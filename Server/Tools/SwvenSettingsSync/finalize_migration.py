"""Create a truthful checkpoint/coverage manifest; never deploy incomplete migration."""
from pathlib import Path
import argparse,json,collections,shutil
from audit_settings import table,sha

def finalize(audit,runtime,repo):
    audit=Path(audit);runtime=Path(runtime);repo=Path(repo);stage=audit/'alignment-v5';candidate=stage/'commonconfig'
    sidecars=audit/'quest-sidecars-final';reference=stage/'reference';reference.mkdir(exist_ok=True)
    for n in ['ws_quest_teleports.txt','ws_quest_locations.txt','ws_quest_navigation.txt']:
        if (sidecars/n).exists():shutil.copy2(sidecars/n,candidate/'setting'/n)
    shutil.copy2(sidecars/'reference/quest.txt',reference/'quest.txt')
    shutil.copy2(audit/'all-native-resources/native-world/MapsGlobalInfo/GlobalMapsInfos.upk',reference/'GlobalMapsInfos.upk')
    # A coherent proposal: hash-bound new portal binary and mapping are staged together,
    # but old Gate hard-coded provenance still prevents deployment until its update.
    portal=audit/'portals-new-geometry'
    shutil.copy2(portal/'teleports.bin',candidate/'scene/teleports.bin')
    shutil.copy2(portal/'ws-teleport-link-map.txt',stage/'ws-teleport-link-map.txt')
    inventory=json.loads((audit/'audit/inventory.json').read_text(encoding='utf-8'))
    live_drift=[]
    for f in inventory['allFiles']:
        if f['side']=='server':
            p=runtime/'bin/commonconfig/setting'/f['file']
            if not p.exists() or sha(p.read_bytes())!=f['sha256']:live_drift.append(str(p))
    align=json.loads((stage/'alignment.json').read_text(encoding='utf-8'))
    # These hashes were taken while staging, before any candidate world writes.
    for f in align['nativePreserved']:
        p=runtime/'bin/commonconfig'/f['path']
        if not p.exists() or sha(p.read_bytes())!=f['sha256']:live_drift.append(str(p))
    diffs=[];manifest=[]
    for p in sorted(candidate.rglob('*')):
        if not p.is_file():continue
        rel=p.relative_to(candidate);base=runtime/'bin/commonconfig'/rel;raw=p.read_bytes();h=sha(raw)
        if not base.exists() or sha(base.read_bytes())!=h:diffs.append({'path':rel.as_posix(),'beforeSha256':sha(base.read_bytes()) if base.exists() else None,'candidateSha256':h,'bytes':len(raw)})
        manifest.append({'path':'bin/commonconfig/'+rel.as_posix(),'sha256':h,'bytes':len(raw)})
    for p,target in [(stage/'ws-teleport-link-map.txt','bin/ws-teleport-link-map.txt'),(reference/'quest.txt','reference/quest.txt'),(reference/'GlobalMapsInfos.upk','reference/GlobalMapsInfos.upk')]:manifest.append({'path':target,'sha256':sha(p.read_bytes()),'bytes':p.stat().st_size})
    state={'phase':'full_inventory_and_guarded_candidate','fully_aligned':False,'ready_to_deploy':False,'deployed':False,
           'remoteTouched':False,'runtimeFilesModified':False,'liveInputDrift':live_drift,
           'clientConfigEntries':359,'resourcePaksIndexed':53,'runtimeSettingFilesInventoried':253,'runtimeTxtFilesAudited':99,
           'changedCandidateFiles':len(diffs),'changedSettingsTxt':sum(d['path'].startswith('setting/') and d['path'].endswith('.txt') for d in diffs),
           'scopeDecision':'Native scripts/AI/spawn/combat event graphs retained; new client content without native semantics quarantined.',
           'blockers':['New backend field/types and unsupported content remain; see per-table report.',
                       'Portal128-slot capacity and Gate/runtime provenance require matched code update.',
                       'One source PHX v9 cannot replace native PHX v10 without a real conversion.',
                       'Legacy-only monster/mining content lacks six selected-client NPC templates.',
                       'Full native world load and gameplay acceptance have not run.'],
           'tests':{'focusedUnitTests':9,'newMissingReferences':0,'scalarLoaderContracts':66,'gui_verified':False},
           'candidate':str(candidate),'documentation':'Documentation/WS_SWVEN_SETTINGS_MIGRATION_20261211.md'}
    (stage/'MIGRATION_STATUS.json').write_text(json.dumps(state,ensure_ascii=False,indent=2),encoding='utf-8')
    (stage/'DO_NOT_DEPLOY.txt').write_text('Incomplete migration candidate. Read MIGRATION_STATUS.json and the migration report. Do not copy over a running server.\n',encoding='ascii')
    (stage/'final-file-changes.json').write_text(json.dumps(diffs,ensure_ascii=False,indent=2),encoding='utf-8')
    (stage/'final-file-manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
    # A complete field/row coverage sheet, including untouched and blocked domains.
    import csv
    with (stage/'coverage.csv').open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.writer(f);w.writerow(['file','status','nativeRows','clientRows','key','clientNewRows','blockedRecords','initialChangedCells','reason'])
        for r in align['tables']:w.writerow([r['file'],r['status'],r.get('serverRows',''),r.get('clientRows',''),' + '.join(r.get('keys',[])),len(r.get('newRows',[])),len(r.get('blocked',[])),r.get('changedCells',0),r.get('reason','')])
    p=repo/'Documentation/WS_CURRENT_PROGRESS.md';text=p.read_text(encoding='utf-8-sig')
    entry='''## 2026-12-11 新客户端全量配置迁移：盘点与转换已落地，尚未部署/完成

用户选择保留现有服务端逻辑，全面对齐新版数据。新增Server/Tools/SwvenSettingsSync，导出359配置、索引53PAK及234组native世界文件；99个TXT/253个setting文件全量盘点，按明确主键/字段生成候选，保留AI、脚本、MDF和SCN刷新。native66类READ标量契约及差分引用撤回已接入，最终新增缺引用0，9项单测通过。107个PHX/NAV可对齐，另外一份PHX真实v9不能盲改v10；新版GMI727链接中583匹配/追加，134受128槽容量限制，另10地形未通过。新商城无售价、签到/副本/多值任务费用/额外属性和新增执行逻辑仍待适配；旧自定义NPC/矿洞缺6个新版模板。不称整套完成。候选compat-audit-20261211/swven-settings-full/alignment-v5有DO_NOT_DEPLOY与MIGRATION_STATUS；运行、源码配置及远程未覆盖，无服务启停、无角色数据修改、无Git提交。详情WS_SWVEN_SETTINGS_MIGRATION_20261211.md。

'''
    if '## 2026-12-11 新客户端全量配置迁移：盘点与转换已落地' not in text:p.write_text(entry+text,encoding='utf-8')
    if live_drift:raise RuntimeError('Live inputs changed concurrently: '+str(live_drift[:4]))
    print(json.dumps({k:state[k] for k in ['changedCandidateFiles','changedSettingsTxt','ready_to_deploy','deployed','liveInputDrift']}))
    return state
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--audit',required=True);p.add_argument('--runtime',required=True);p.add_argument('--repo',required=True);a=p.parse_args();finalize(a.audit,a.runtime,a.repo)
