"""Current WS30236 resource plus explicitly sourced C# common passive stats."""
from pathlib import Path
import argparse,csv,io,json,hashlib,sys
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE.parent))
from catalog import crypto
from native_config import read_table,write_table,Modifiers
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    p=argparse.ArgumentParser();p.add_argument('--setting',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(exist_ok=True)
    client_path=Path('D:/WSCY/CQYH_无双/CQYH_无双/MMOGame/Config/aura.txt');reference=Path('D:/TLCY/天龙传永/游戏数据/Database/System/技能数据/Buff数据/30236-道尊御灵.txt')
    ref=json.loads(reference.read_text(encoding='utf-8-sig'));assert ref['Buff编号']==30236
    attrs={int(d['属性']):[int(d[k]) for k in ('零级','一级','二级','三级')] for d in ref['属性增减']};assert set(attrs)=={7,16}
    key=crypto.load_tables(Path('D:/客户端加解密/keys/ws_pos_tables.bin'),None);text,_,_=crypto.source_text(client_path.read_bytes(),key)
    actual=next(r for r in csv.DictReader(io.StringIO(text),delimiter='\t') if r['TemplateID']=='30236')
    h,rs,e=read_table(a.setting/'aura.txt');assert not any(len(r)==len(h) and r[h.index('TemplateID')]=='30236' for r in rs),'Already integrated'
    tree=Modifiers(a.setting/'modifier_tree.mdf');atk=tree.node(0,1,(7,(1,'X1'),0),'Taoist_Domain');hp=tree.node(0,1,(16,(2,'X2'),0),'Taoist_Domain');tree.chain([atk,hp])
    d={k:actual.get(k,'0') or '0' for k in h}
    for k in h:
        if k.startswith(('On','Before','After')) and k.endswith('ID'):d[k]='0'
    d.update(TemplateID='30236',Group='30236',Type='0',Category='1',Duration=str(ref['Buff持续时间']),Interval='0',Delay='0',RemoveWhenDead='1',SaveToDB='0',CanDispel='0',OnAppendID=str(atk),InitStackCount='1',MaxStackCount='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',StackSameGroupSameCaster='3',StackSameGroupDiffCaster='3')
    rs.append([d[k] for k in h]);write_table(a.output/'aura.txt',h,rs,e);tree.write(a.output/'modifier_tree.mdf')
    bonuses=[{'Rank':i,'MaxPhyAttack':attrs[7][i],'MaxHp':attrs[16][i]} for i in range(4)]
    (a.output/'taoist_domain.txt').write_text('Rank\tMaxPhyAttack\tMaxHp\n'+''.join(f"{r['Rank']}\t{r['MaxPhyAttack']}\t{r['MaxHp']}\n" for r in bonuses),encoding='utf-8')
    m={'input_hashes':{n:sha(a.setting/n) for n in ('aura.txt','modifier_tree.mdf')},'nodes':tree.added,'client_aura_sha256':sha(client_path),'reference':str(reference),'reference_sha256':sha(reference),'bonuses':bonuses,'basis':'Common3022 foundation only. WS contains30236 resource but native row absent. Flat maximum physical attack5/10/15/20 and maximum HP100/200/300/500 are exact C#30236 attrs7/16, verified against its attribute enum; these are explicit reference-based restoration choices, not asserted official WS balance. Distinct-family additional summon uses native3022X2=1 and C#child ignore-other-family/count1 contract, not an unrestricted third pet. Native role cap remains6, Moon excluded from core count. Normal spawn hooks refresh learned passive, use native188 expression for skill progress, then original newborn full HP. Tick refresh removes/updates independent rollback aura on passive changes without healing existing pets.3022r1 fusion/r2 extra damage and3108 not implemented by this profile. No ABI/client changes; matching C++ hooks required.','gui_verified':False,'ws_verified':False}
    (a.output/'manifest.json').write_text(json.dumps(m,ensure_ascii=False,indent=2),encoding='utf-8')
if __name__=='__main__':main()
