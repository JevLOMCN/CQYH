"""Native Rapid Fire, typed timer correction and authoritative shot states."""
from pathlib import Path
import csv,io,json,hashlib,struct
from native_config import Modifiers,read_table,write_table
from catalog import ROOT,crypto
BASE=Path(r'D:\1.05\compat-audit-20261127\class-skill-audit-20261129')
def main():
    source=BASE/'archer-child-cache-candidate';out=BASE/'archer-rapid-candidate';out.mkdir(exist_ok=True)
    tree=Modifiers(source/'modifier_tree.mdf')
    #264 already routes to the Sorcerer private summon extension. Only the two
    # newly authored Archer timers move; never renumber legacy/Sorcerer nodes.
    moved=[]
    for i in range(tree.count):
        off=12+i*3236;name=tree.blob[off+24:off+152].split(b'\0')[0]
        if name.startswith((b'Archer_FocusRankTimer_',b'Archer_HunterRankTimer_')):
            assert struct.unpack_from('<i',tree.blob,off+20)[0]==264
            struct.pack_into('<i',tree.blob,off+20,265);moved.append(i)
    assert len(moved)==2
    tree.original=bytes(tree.blob)
    def node(kind,key,params=(0,0,0),yes=0,no=0):
        n=tree.node(kind,key,params,'Archer_RapidFire');tree.link(n,yes=yes,no=no);return n
    children={0:(20571,20572,0),1:(20538,20539,20540),2:(20541,20543,0),3:(20532,20533,0)}
    roots={};append={}
    for rune,ids in children.items():
        fire=node(1,140,ids);callback=0
        # Actual WS description: Basic Shooting, Assault, Evasive Shot.
        for sid in (2041,2048,2056):callback=node(1,36,(sid,65535,0),yes=fire,no=callback)
        append[20570+rune]=node(0,14,(2,callback,0))
        roots[rune]=node(0,69,(20570+rune,0,(1,'X1')))
    damage=node(1,1,((1,'X1'),(2,'X2'),0))
    sh,sr,se=read_table(source/'spell.txt')
    child_ids={str(s) for ids in children.values() for s in ids if s}
    changed=[]
    for row in sr:
        if len(row)<len(sh):continue
        ident=row[sh.index('SpellCommonAttribute.ID')]
        if ident=='2057':
            rune=int(row[sh.index('SpellCommonAttribute.RuneSlotID')]);values={'OnCast':str(roots[rune]),'LockType':'0','TargetRelationship':'1'}
        elif ident in child_ids:
            values={'OnCast':'101','BeforeEffect':str(damage),'LockType':'1','RangeType':'0','TargetObjectType':'3','TargetRelationship':'4',
              'CastType':'1','InitialCostValue':'0','InitialCostValuePct':'0','SelfCoolDown':'0','GroupCoolDown':'','CasterCCLimitBits':'0',
              'Speed':'2133','OnExCast1':'0','OnExCast2':'0','OnExCast3':'0','OnExCast4':'0','OnExCast5':'0'}
        else:continue
        for key,value in values.items():row[sh.index('SpellCommonAttribute.'+key)]=value
        changed.append({'spell':ident,'values':values})
    ah,ar,ae=read_table(source/'aura.txt')
    keys=crypto.load_tables(Path(r'D:\客户端加解密\keys\ws_pos_tables.bin'),None)
    text,_,_=crypto.source_text(Path(r'D:\WSCY\CQYH_无双\CQYH_无双\MMOGame\Config\aura.txt').read_bytes(),keys)
    client={r['TemplateID']:r for r in csv.DictReader(io.StringIO(text),delimiter='\t')}
    for ident in append:
        assert not any(len(r)>=len(ah) and r[ah.index('TemplateID')]==str(ident) for r in ar)
        r={k:'0' for k in ah};r.update({k:v for k,v in client[str(ident)].items() if k in r and v!=''})
        r.update(TemplateID=str(ident),Group=str(ident),Category='1',TimeCover='0',StackResetTime='1',StackSameIdSameCaster='1',StackSameIdDiffCaster='1',StackSameTypeSameCaster='1',StackSameTypeDiffCaster='3',InitStackCount='1',MaxStackCount='1',RemoveWhenDead='1',SaveToDB='0',Interval='0',CanDispel='1',OnAppendID=str(append[ident]))
        ar.append([r[k] for k in ah])
    write_table(out/'spell.txt',sh,sr,se);write_table(out/'aura.txt',ah,ar,ae);tree.write(out/'modifier_tree.mdf')
    (out/'spell_var.txt').write_bytes((source/'spell_var.txt').read_bytes())
    manifest={'staged_only':True,'moved_timer_nodes':moved,'nodes':tree.added,'changes':changed,
      'basis':'Rapid Fire actual WS designated roots2041/2048/2056;2 extra arrows, Phantom3; original5s/9s durations and26s Seamless CD retained. Native scanner prioritizes distinct enemies of the same object category, then original target. Every arrow aimed repeatedly at one target gets existing childX4=7000 final damage rate, including primary; no direct HP write. Child X1 flat/X2 coefficient retained as reconstructed parameter interpretation; X3 remains unassigned rather than inventing an effect.2133cm/s follows reference60ms/grid. No fake projectile/hit packets.',
      'input_hashes':{n:hashlib.sha256((ROOT/'setting'/n).read_bytes()).hexdigest() for n in ('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf')}}
    (out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8');print(str(out))
if __name__=='__main__':main()
