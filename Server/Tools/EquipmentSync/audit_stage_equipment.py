"""Client-authoritative fixed equipment fields; runtime baseline; no deployment."""
from pathlib import Path
import csv,io,json,sys,hashlib,collections
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'WsSettingsSync'))
import ws_settings_sync as crypto
import sync_basics as basic
CLASSES={'clsArcher','clsRogue','clsSpear','clsSorcerer'}
FIXED=['PhyAtk','MaxPhyAtk','MagAtk','MaxMagAtk','TaoAtk','MaxTaoAtk','StabAtk','MaxStabAtk','ArcheryAtk','MaxArcheryAtk','PhyDef','MaxPhyDef','MagDef','MaxMagDef','MaxHp','MaxMp','Accurate','Agility','AtkSpeed','MagDodge']
REQUIRE=['RequireMaxPhyAtk','RequireMaxMagAtk','RequireMaxTaoAtk','RequireMaxStabAtk','RequireMaxArcheryAtk']
def main():
    out=Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
    runtime=Path(sys.argv[2]) if len(sys.argv)>2 else Path(r'D:\1.05\server-runtime-ws\bin\commonconfig\setting')
    client=Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config')
    keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    raw=(client/'item_armor.txt').read_bytes();txt,_,_=crypto.source_text(raw,keys);ch,cp,cr,ce=basic.load(txt.encode('utf-8-sig'))
    live=(runtime/'item_armor.txt').read_bytes();sh,sp,sr,se=basic.load(live)
    by_id={};duplicates=[]
    for row in cr:
        if row['ID'] in by_id and by_id[row['ID']]!=row:duplicates.append(row['ID'])
        by_id[row['ID']]=row
    assert not duplicates,duplicates
    fast_raw=(client/'item_armor_fast.txt').read_bytes();fast_text,_,_=crypto.source_text(fast_raw,keys);fast_rows=basic.load(fast_text.encode('utf-8-sig'))[2]
    fast_only=[];fast_conflicts=[]
    for row in fast_rows:
        ident=row['ID']
        if not ident.isdigit() or int(ident)<=0 or not (set(row.get('RequireClass','').split(','))&CLASSES):continue
        if ident not in by_id:by_id[ident]=row;fast_only.append(ident)
        elif any(int(row.get(f) or 0)!=int(by_id[ident].get(f) or 0) for f in FIXED):
            fast_conflicts.append(ident)
    server={r['ID']:r for r in sr};changes=[];missing=[];added=[];blocked=[]
    for field in FIXED+REQUIRE:
        assert field in ch
        if field not in sh:
            sh.append(field)
            for row in sr:row[field]='0'
    enum_text=Path(__file__).resolve().parents[2].joinpath('Common/define/item_def.h').read_text(encoding='utf-8-sig')
    for ident,new in by_id.items():
        if not ident.isdigit() or int(ident)<=0:continue
        if not (set(new.get('RequireClass','').split(','))&CLASSES):continue
        old=server.get(ident)
        if old is None:
            missing.append(ident)
            unsupported=[new.get(k) for k in ['Type','SubType','SubSubType','DurType'] if new.get(k) and not new[k].isdigit() and new[k] not in enum_text]
            if unsupported:blocked.append({'id':ident,'unsupported':unsupported});continue
            row={k:new.get(k,'') for k in sh}
            for k in FIXED+REQUIRE:row[k]=new.get(k) or '0'
            sr.append(row);server[ident]=row;added.append(ident);continue
        fields={}
        for field in FIXED+REQUIRE:
            oldval=int(old.get(field) or 0);newval=int(new.get(field) or 0)
            if oldval!=newval or old.get(field,'')=='':fields[field]={'before':oldval,'after':newval,'explicit_zero':old.get(field,'')=='' and newval==0}
            old[field]=str(newval)
        for field in ['RequireClass','RequireLevel','RequireGender']:
            if new.get(field,'') and old.get(field,'')!=new[field]:fields[field]={'before':old.get(field),'after':new[field]};old[field]=new[field]
        if fields:changes.append({'id':ident,'class':new.get('RequireClass'),'subtype':new.get('SubType'),'fields':fields})
    candidate=basic.dump((sh,sp,sr,se));(out/'item_armor.txt').write_bytes(candidate)
    counts={cl:{'client_exclusive':sum(r.get('RequireClass')==cl for r in cr),'missing_before':sum(r['ID'] in missing and r.get('RequireClass')==cl for r in cr),'changed_exclusive':sum(r['class']==cl for r in changes)} for cl in sorted(CLASSES)}
    report={'deployed':False,'baseline':str(runtime/'item_armor.txt'),'baseline_sha256':crypto.sha(live),'client_sha256':crypto.sha(raw),'candidate_sha256':crypto.sha(candidate),'fast_sha256':crypto.sha(fast_raw),'fast_only_ids':fast_only,'fast_overlap_stat_conflicts_retained_normal':fast_conflicts,'counts':counts,'changes':changes,'missing':missing,'added':added,'blocked':blocked,'new_columns':[f for f in FIXED+REQUIRE if f not in basic.load(live)[0]],'preserve_nonfixed_server_effects':True}
    (out/'manifest.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    print(json.dumps({k:v for k,v in report.items() if k not in ['changes']},ensure_ascii=True))
if __name__=='__main__':main()
