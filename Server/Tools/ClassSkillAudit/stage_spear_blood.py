"""Burning Blood learned passive: actual loss counters and finite stacked bonus."""
from pathlib import Path
import csv,hashlib,io,json
from catalog import ROOT,crypto
from native_config import Modifiers,read_table,write_table
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    setting=ROOT/'setting';out=BASE/'spear-blood-candidate';out.mkdir(exist_ok=True);tree=Modifiers(setting/'modifier_tree.mdf')
    def node(kind,key,args=(0,0,0)):return tree.node(kind,key,args,'Spear_Blood')
    equip=node(0,192,(2,0,0));learn=node(0,142,(2,1211,0));tree.link(learn,no=equip)
    h,rs,e=read_table(setting/'spell.txt')
    for row in rs:
        if len(row)<len(h) or row[h.index('SpellCommonAttribute.ID')]!='1211':continue
        row[h.index('SpellCommonAttribute.OnLearn')]=str(learn);row[h.index('SpellCommonAttribute.OnEquip')]=str(node(0,268,(1211,0,0)))
    write_table(out/'spell.txt',h,rs,e)
    h,rs,e=read_table(setting/'aura.txt');existing={r[h.index('TemplateID')] for r in rs if len(r)>=len(h)}
    ks=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    txt,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),ks)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(txt),delimiter='\t')}
    for sid in (12110,12111,12112,12114):
        assert str(sid) not in existing
        src=client[str(sid)];row={k:src.get(k,'0') or '0' for k in h};buff=sid in (12111,12114)
        row.update(TemplateID=str(sid),Group=str(sid),Category='1',Type='0',Duration='8000' if buff else '7200000',Interval='0',Delay='0',OnAppendID='0',AfterStackID=str(node(0,4,(35 if sid==12111 else 34,0,0))) if buff else '0',OnRemoveID='0',OnTimeupID='0',RemoveWhenDead='1',SaveToDB='0',CanDispel='1' if buff else '0',InitStackCount='1',MaxStackCount='5' if buff else '1',StackSameIdSameCaster='2' if buff else '1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='3',StackSameTypeDiffCaster='3',StackResetTime='1',EffectValue='300' if buff else '0',EffectValueX='0',EffectPct='0',EffectPctX='0')
        rs.append([row[k] for k in h])
    write_table(out/'aura.txt',h,rs,e);tree.write(out/'modifier_tree.mdf')
    manifest={'input_hashes':{n:hashlib.sha256((setting/n).read_bytes()).hexdigest() for n in ('spell.txt','aura.txt','modifier_tree.mdf')},'nodes':tree.added,
      'basis':'1211learned passive occupies remaining native passive2; no slot expansion. Fury12110actual lostHP counter, nativeX1=100damage/rune2=50; Roaming12112actual damaging attack count thresholdnativeX2=60. Damageunits/countunits explicitly reconstruct WSdescription since C#generic counters incomplete. NativeX3effect duration5.063..8.063s or15.063s prolonged, not reference30/40s. C#12111/14authoritative3percent perstack,max5, nativeEffectValue300 and Char4addA to actualDmgEnhance/Resist (Char3AddBwouldmultiply zero and have no effect). Real dealtbullet/DoT HP loss only, no overkill/shieldabsorption counts; incoming only damaging attack, notDoTtick. Counter stored in own auraExtraData; no cross-role staticstate. Modechange removes incompatible counters/boosts; rune3keepsboth. Naturalprobabilities unchanged; originalX2=60retained despite long trigger, no fabricated lower threshold.'}
    manifest['basis']+=' Holy compatibility: native32is fixed undead-only, WS68maximumHoly applies random0..maxagainstalltargets; realm/roar authored auras now contribute random extraafterdefense, AoEquarter conservative basedon maxTargets. Subtract only those aura contributions from legacyundead term to avoid doublecounting; original weaponHoly retained. Gate32notcopiedto unrelatedWS32; tests use real ordinary2191damage and nativeMaxPhyDefdecay, not nonexistent sharedHoly32.'
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8');print(out)
if __name__=='__main__':main()
