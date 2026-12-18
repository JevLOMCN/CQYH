"""Serial Taoist rebasing from one immutable snapshot; never deploys."""
from pathlib import Path
from collections import Counter
import argparse,hashlib,json,shutil,struct,subprocess,sys,time
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from catalog import ROOT
from native_config import read_table
FILES=('spell.txt','spell_var.txt','modifier_tree.mdf','aura.txt','npc.txt','pet.txt','new_ai.txt','missile.txt')
OPTIONALS=('taoist_moon.txt','taoist_domain.txt')
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    p=argparse.ArgumentParser();p.add_argument('--setting',type=Path,default=ROOT/'setting');p.add_argument('--output',type=Path);p.add_argument('--profile',choices=['core','support','moon','strengthen','four','four_holy','native_cap','summon_chance','domain','all'],default='core');a=p.parse_args()
    out=(a.output or BASE/('serial-'+a.profile+'-'+time.strftime('%Y%m%d-%H%M%S'))).resolve()
    assert out.is_relative_to(BASE.resolve()),'Output must stay inside owned Taoist directory'
    assert not out.exists(),'Use a new output folder; keep prior generation evidence'
    out.mkdir(parents=True);snapshot=out/'input';snapshot.mkdir();hashes={}
    for n in (*FILES,*(n for n in OPTIONALS if (a.setting/n).exists())):
        source=a.setting/n;hashes[n]=sha(source);shutil.copyfile(source,snapshot/n)
    assert all(sha(a.setting/n)==digest==sha(snapshot/n) for n,digest in hashes.items()),'Input changed while snapshotting'
    scripts=['stage_core.py'] if a.profile=='core' else ['stage_core.py','stage_shield.py','stage_moon.py','stage_strengthen.py','stage_basic_variants.py']
    if a.profile=='support':scripts=['stage_shield.py','stage_basic_variants.py']
    if a.profile=='moon':scripts=['stage_moon.py']
    if a.profile=='strengthen':scripts=['stage_strengthen.py']
    if a.profile=='four':scripts=['stage_four.py']
    if a.profile=='four_holy':scripts=['stage_four_holy.py']
    if a.profile=='native_cap':scripts=['stage_native_cap.py']
    if a.profile=='summon_chance':scripts=['stage_summon_chance.py']
    if a.profile=='domain':scripts=['stage_domain.py']
    previous=snapshot;stages=[]
    for i,script in enumerate(scripts,1):
        dest=out/(str(i)+'-'+script.removeprefix('stage_').removesuffix('.py'));dest.mkdir()
        result=subprocess.run([sys.executable,str(BASE/script),'--setting',str(previous),'--output',str(dest)],capture_output=True,text=True)
        (out/(str(i)+'-generation.log')).write_text(result.stdout+result.stderr,encoding='utf-8')
        assert result.returncode==0,('Generation failed',script,result.returncode)
        m=json.loads((dest/'manifest.json').read_text(encoding='utf-8'))
        assert all(sha(previous/n)==digest for n,digest in m['input_hashes'].items()),('Stage input identity mismatch',script)
        for n in (*FILES,*OPTIONALS):
            if not (dest/n).exists() and (previous/n).exists():shutil.copyfile(previous/n,dest/n)
        stages.append({'script':script,'input_hashes':m['input_hashes'],'manifest':str(dest/'manifest.json')});previous=dest
    # Every other profession and unrelated Taoist row must remain byte-equal
    # after TSV decoding; original packed MDF records must remain exact bytes.
    allowed={'spell.txt':{'3019','3020','3021','3028','30280'},'spell_var.txt':{'30280'}}
    if a.profile=='support':allowed={'spell.txt':{'3025','3015'},'aura.txt':{'30250','30252','30254','30256'}}
    if a.profile=='moon':allowed={'spell.txt':{'3024','6068','6069','6070','60690'},'spell_var.txt':{'6068','6069','6070','60690'},'aura.txt':{'60690'},'npc.txt':{'2481','2482','2483','2484'},'new_ai.txt':{'2481','2482','2483','2484'},'pet.txt':{'10','11','12','13'}}
    if a.profile=='strengthen':allowed={'spell.txt':{'31040'},'aura.txt':{'31010','31011','31040'}}
    if a.profile=='four':allowed={'spell.txt':{'3027'},'aura.txt':{'30270','30272','30273','30274','30276'}}
    if a.profile=='four_holy':allowed={'aura.txt':{'30274'}}
    if a.profile=='native_cap':allowed={'spell.txt':{'3003','3008'}}
    if a.profile=='summon_chance':allowed={'spell_var.txt':{'3008'}}
    if a.profile=='domain':allowed={'aura.txt':{'30236'}}
    if a.profile=='all':
        allowed['spell.txt']|={'3024','3025','3015','6068','6069','6070','60690','31040'}
        allowed['spell_var.txt']|={'6068','6069','6070','60690'}
        allowed.update({'aura.txt':{'30250','30252','30254','30256','60690','31010','31011','31040'},'npc.txt':{'2481','2482','2483','2484'},'new_ai.txt':{'2481','2482','2483','2484'},'pet.txt':{'10','11','12','13'}})
    keys={'spell.txt':'SpellCommonAttribute.ID','spell_var.txt':'ID','aura.txt':'TemplateID','npc.txt':'TemplateID','new_ai.txt':'AIID','pet.txt':'ID'}
    preserved={}
    for n in FILES:
        if n=='modifier_tree.mdf':continue
        if n not in allowed:assert sha(snapshot/n)==sha(previous/n);continue
        h,b,e=read_table(snapshot/n);hh,c,ee=read_table(previous/n);assert (h,e)==(hh,ee)
        idx=h.index(keys[n]);untouched=lambda rs:Counter(tuple(r) for r in rs if len(r)<=idx or r[idx] not in allowed[n])
        assert untouched(b)==untouched(c),('Unrelated rows changed',n)
        if n=='spell.txt' and a.profile=='native_cap':
            ri=h.index('SpellCommonAttribute.RuneSlotID');keep=lambda rs:Counter(tuple(r) for r in rs if len(r)>ri and r[idx] in ('3003','3008') and r[ri]!='0')
            assert keep(b)==keep(c),'Advanced summon rune rows changed'
        if n=='spell_var.txt' and a.profile=='summon_chance':
            ri=h.index('RuneSlotID');keep=lambda rs:Counter(tuple(r) for r in rs if len(r)>ri and r[idx]=='3008' and r[ri]!='3')
            assert keep(b)==keep(c),'Other Divine Beast rune variable rows changed'
        if n=='spell.txt' and a.profile in ('all','support'):
            ri=h.index('SpellCommonAttribute.RuneSlotID');keep=lambda rs:Counter(tuple(r) for r in rs if len(r)>ri and r[idx]=='3015' and r[ri]!='2')
            assert keep(b)==keep(c),'Unrelated Wuji rune changed'
        preserved[n]=sum(untouched(b).values())
    raw=(snapshot/'modifier_tree.mdf').read_bytes();final=(previous/'modifier_tree.mdf').read_bytes();assert final[12:len(raw)]==raw[12:]
    assert all(sha(a.setting/n)==digest for n,digest in hashes.items()),'Source baseline drifted during generation; do not deploy'
    manifest={'input_hashes':hashes,'profile':a.profile,'final_setting':str(previous),'stages':stages,'preserved_rows':preserved,'preserved_mdf_nodes':struct.unpack_from('<i',raw,8)[0],'output_hashes':{n:sha(previous/n) for n in (*FILES,*OPTIONALS) if (previous/n).exists()},'requires_all_supplemental_hooks':a.profile=='all','requires_domain_hooks':a.profile=='domain','experimental_remaining_boundaries':'See TAOIST.md; all-profile is not fully implemented/accepted','deployed':False,'ws_verified':False,'gui_verified':False}
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
    print(json.dumps({'success':True,'profile':a.profile,'manifest':str(out/'manifest.json'),'final_setting':str(previous),'preserved_mdf_nodes':manifest['preserved_mdf_nodes']}))
if __name__=='__main__':main()
